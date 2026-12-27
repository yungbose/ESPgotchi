#include "lebu_sound.h"
#include "mixer.h"
#include "voice_gate.h"
#include <stdatomic.h>
#include <string.h>
#include "driver/gpio.h"
#include "driver/i2s_std.h"
#include "esp_attr.h"
#include "esp_board_manager_includes.h"
#include "esp_codec_dev.h"
#include "esp_codec_dev_defaults.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/task.h"

enum { FRAME = 160, EVENTS = 32, HITS = 2 * GRAINS };
/* One writer and one reader. Publish only after copying a whole batch.
 * Grains cannot fill the event queue or keep a finger moving. */
static lebu_event_t events[EVENTS];
static lebu_grain_t hits[HITS];
static atomic_uint event_in, event_out, hit_in, hit_out;
static _Atomic float rubbing = -1;
static atomic_bool enabled;
static atomic_bool heard;
static atomic_int volume = 1000;
static atomic_bool sounding;
static atomic_uint_least32_t gaps;

uint32_t sound_gaps(void) { return atomic_load(&gaps); }
/* The speaker ran out of samples. */
static bool IRAM_ATTR ran_dry(i2s_chan_handle_t h, i2s_event_data_t *e, void *ctx)
{
    (void)h; (void)e; (void)ctx;
    if (atomic_load(&sounding)) atomic_fetch_add(&gaps, 1);
    return false;
}

bool sound_voice(void) { return atomic_exchange(&heard, false); }

void sound_volume(float gain)
{
    atomic_store(&volume, (int)(1000 * clampf(gain, 0, 1)));
}

void device_events(lebu_t *l)
{
    bool audio = atomic_load(&enabled);
    unsigned write = atomic_load(&event_in);
    lebu_event_t e;
    /* Leave pending events with Lebu until there is room. Never pop and discard. */
    while ((!audio || write - atomic_load(&event_out) < EVENTS) && lebu_event(l, &e)) {
        haptic_event(e);
        if (audio) events[write++ % EVENTS] = e;
    }
    atomic_store(&event_in, write);

    lebu_grain_t grains[GRAINS];
    int n = lebu_grains(l, grains);
    if (n && grains[0].strength > .5f) haptic_grain();
    if (!audio) return;
    write = atomic_load(&hit_in);
    unsigned read = atomic_load(&hit_out);
    for (int i = 0; i < n && write - read < HITS; i++) hits[write++ % HITS] = grains[i];
    atomic_store(&hit_in, write);
    atomic_store(&rubbing, lebu_rubbing(l));
}

static void play_pending(void)
{
    unsigned read = atomic_load(&event_out), end = atomic_load(&event_in);
    while (read != end) mixer_event(events[read++ % EVENTS]);
    atomic_store(&event_out, read);

    read = atomic_load(&hit_out);
    end = atomic_load(&hit_in);
    while (read != end) {
        lebu_grain_t g = hits[read++ % HITS];
        mixer_grain(g.strength, g.across, g.lcd);
    }
    atomic_store(&hit_out, read);
    float speed = atomic_exchange(&rubbing, -1.f);
    if (speed >= 0) mixer_rub(speed);
}

static void stream(esp_codec_dev_handle_t codec, gpio_num_t pa)
{
    voice_gate_t gate = {0};
    int16_t mic[FRAME], out[FRAME];
    int silent = 32;
    bool last_playing = false;
    float gain = 0;
    while (esp_codec_dev_read(codec, mic, sizeof mic) == ESP_CODEC_DEV_OK) {
        play_pending();
        float target = atomic_load(&volume) * .001f;
        bool playing = mixer_render(out, FRAME);
        if (playing && (target > 0 || gain > 0)) {
            /* Enable over queued zeros. Ramp up the first millisecond and
             * slew volume changes so neither can introduce a step. */
            if (silent == 32 && gpio_set_level(pa, 1) != ESP_OK) break;
            silent = 0;
            float delta = (target - gain) * (1.f / 16);
            for (int i = 0; i < FRAME; i++)
                out[i] = (int16_t)(out[i] * (i < 16 ? gain + delta * i : target));
            gain = target;
        } else {
            if (playing) memset(out, 0, sizeof out);
            if (silent < 32 && ++silent == 32 && gpio_set_level(pa, 0) != ESP_OK) break;
            gain = 0;
        }
        /* Count DMA gaps for the same two frames even when the speaker is muted. */
        atomic_store(&sounding, playing || last_playing);
        last_playing = playing;
        if (esp_codec_dev_write(codec, out, sizeof out) != ESP_CODEC_DEV_OK) break;
        /* Allow the last two 10 ms frames to clear DMA before starting
         * either the 400 ms microphone tail or the 300 ms PA timeout. */
        if (voice_gate_feed(&gate, mic, silent <= 2)) atomic_store(&heard, true);
    }
}

static void release_channel(i2s_chan_handle_t channel)
{
    i2s_chan_info_t info;
    if (!channel) return;
    if (i2s_channel_get_info(channel, &info) == ESP_OK && info.is_enabled) i2s_channel_disable(channel);
    i2s_del_channel(channel);
}

static void audio_task(void *arg)
{
    (void)arg;
    periph_i2s_config_t *profile = NULL;
    periph_gpio_handle_t *pa = NULL;
    i2s_chan_handle_t tx = NULL, rx = NULL;
    audio_codec_i2c_cfg_t bus = {.addr = 0x19 << 1, .clock_speed_hz = 400000};
    const audio_codec_ctrl_if_t *ctrl = NULL;
    const audio_codec_data_if_t *data = NULL;
    const audio_codec_if_t *chip = NULL;
    esp_codec_dev_handle_t codec = NULL;

    /* The engine's optional audio_dac stays unopened. Its one I2S handle
     * cannot serve both directions and its DMA buffers are too long. */
    if (esp_board_periph_get_config("i2s_audio_out", (void **)&profile) != ESP_OK ||
        esp_board_periph_ref_handle("gpio_pa_control", (void **)&pa) != ESP_OK ||
        esp_board_periph_ref_handle("i2c_master", &bus.bus_handle) != ESP_OK) goto failed;

    i2s_chan_config_t chan = I2S_CHANNEL_DEFAULT_CONFIG(profile->port, profile->role);
    chan.dma_desc_num = 4;
    chan.dma_frame_num = FRAME / 2;
    chan.auto_clear = true;
    if (i2s_new_channel(&chan, &tx, &rx) != ESP_OK ||
        i2s_channel_init_std_mode(tx, &profile->i2s_cfg.std) != ESP_OK ||
        i2s_channel_init_std_mode(rx, &profile->i2s_cfg.std) != ESP_OK ||
        i2s_channel_register_event_callback(tx, &(i2s_event_callbacks_t){.on_send_q_ovf = ran_dry}, NULL) != ESP_OK ||
        i2s_channel_enable(tx) != ESP_OK || i2s_channel_enable(rx) != ESP_OK) goto failed;

    audio_codec_i2s_cfg_t i2s = {.port = profile->port, .tx_handle = tx, .rx_handle = rx};
    data = audio_codec_new_i2s_data(&i2s);
    ctrl = audio_codec_new_i2c_ctrl(&bus);
    if (!ctrl || !data) goto failed;
    es8311_codec_cfg_t cfg = {
        .ctrl_if = ctrl,
        .dac_cfg = {.ref_dac_ch = -1, .real_adc_data_ch = -1},
        .pa_cfg = {.pa_pin = -1, .hw_gain = {.pa_voltage = 5.f, .codec_dac_voltage = 3.3f}}
    };
    chip = es8311_codec_new(&cfg);
    if (!chip) goto failed;
    esp_codec_dev_cfg_t dev = {.dev_type = ESP_CODEC_DEV_TYPE_IN_OUT, .codec_if = chip, .data_if = data};
    codec = esp_codec_dev_new(&dev);
    esp_codec_dev_sample_info_t fmt = {.sample_rate = 16000, .bits_per_sample = 16, .channel = 1};
    if (!codec || esp_codec_dev_open(codec, &fmt) != ESP_CODEC_DEV_OK ||
        esp_codec_dev_set_in_gain(codec, 30.f) != ESP_CODEC_DEV_OK ||
        esp_codec_dev_set_out_vol(codec, 72) != ESP_CODEC_DEV_OK) goto failed;
    stream(codec, pa->gpio_num);

failed:
    atomic_store(&enabled, false);
    ESP_LOGW("lebu_sound", "ES8311 unavailable, continuing without audio");
    if (pa) gpio_set_level(pa->gpio_num, 0);
    if (codec) esp_codec_dev_delete(codec);
    if (chip) audio_codec_delete_codec_if(chip);
    if (ctrl) audio_codec_delete_ctrl_if(ctrl);
    if (data) audio_codec_delete_data_if(data);
    release_channel(rx);
    release_channel(tx);
    if (bus.bus_handle) esp_board_periph_unref_handle("i2c_master");
    if (pa) esp_board_periph_unref_handle("gpio_pa_control");
    vTaskDeleteWithCaps(NULL);
}

void sound_start(const pak_t *pak)
{
    static bool started;
    if (started) return;
    started = true;
    mixer_reset();
    for (int i = 0; i < MIX_SOUNDS; i++) {
        pak_item_t item;
        if (mixer_names[i] && pak_find(pak, mixer_names[i], &item) && (item.flags & PAK_RAW) && item.rgb)
            mixer_set(i, (const int16_t *)item.rgb, item.rgb_n / 2);
    }
    atomic_store(&enabled, true);
    if (xTaskCreatePinnedToCoreWithCaps(audio_task, "lebu_sound", 6144, NULL, 6, NULL, 0,
                                        MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) != pdPASS) {
        atomic_store(&enabled, false);
        ESP_LOGW("lebu_sound", "Cannot start audio task, continuing without audio");
    }
}
