#include "lebu_sound.h"
#include <stdatomic.h>
#include "esp_timer.h"
#include "raylib_lite_example_board.h"

static esp_timer_handle_t timer, burst;
static atomic_bool running, pending;
static int64_t stopped, burst_at;

static void motor_off(void *arg)
{
    (void)arg;
    raylib_lite_example_board_haptic_set(0);
    stopped = esp_timer_get_time();
    atomic_store(&running, false);
}

/* Both the game and the delayed burst can request a pulse. Only the owner
 * of the motor touches its accounting, until motor_off hands it back. */
static bool pulse(int strength, int us, bool bursting)
{
    static int64_t started;
    static struct { int64_t end; int duration; } pulses[42];
    static int next;
    int64_t now = esp_timer_get_time();
    /* Keep the motor free even if timer dispatch itself is a little late. */
    bool reserve = !bursting && atomic_load(&pending);
    if (reserve && now + us + 7000 >= burst_at) return false;
    if (atomic_exchange(&running, true)) return false;
    if (now - stopped < 6000) goto skip;
    if (!timer) {
        const esp_timer_create_args_t args = {.callback = motor_off, .name = "lebu_motor"};
        if (raylib_lite_example_board_haptic_init() != ESP_OK || esp_timer_create(&args, &timer) != ESP_OK) goto skip;
    }

    /* Charge the actual on-time, including timer delays. Even the shortest
     * pulse costs 6 ms, so at most 41 fit in the rolling budget. */
    if (started) {
        pulses[next].end = stopped;
        pulses[next].duration = (int)(stopped - started);
        next = (next + 1) % 42;
        started = 0;
    }
    int used = 0;
    for (int i = 0; i < 42; i++)
        if (now - pulses[i].end < 1000000) used += pulses[i].duration;
    int reserved = reserve ? 45000 : 0;
    if (used + us + reserved > 249000) goto skip;  /* leave 1 ms for timer dispatch */
    started = esp_timer_get_time();
    if (raylib_lite_example_board_haptic_set(strength) != ESP_OK || esp_timer_start_once(timer, us) != ESP_OK) {
        motor_off(NULL);
        return false;
    }
    return true;
skip:
    atomic_store(&running, false);
    return false;
}

static void burst_now(void *arg)
{
    (void)arg;
    pulse(90, 45000, true);
    atomic_store(&pending, false);
}

void haptic_grain(void)
{
    static int64_t next;
    int64_t now = esp_timer_get_time();
    if (now >= next && pulse(18, 6000, false)) next = now + 90000;
}

void haptic_event(lebu_event_t e)
{
    static int64_t next_click;
    int64_t now = esp_timer_get_time();
    switch (e.id) {
    case EV_BURST:
        if (atomic_load(&pending)) return;
        if (!burst) {
            const esp_timer_create_args_t args = {.callback = burst_now, .name = "lebu_burst"};
            if (esp_timer_create(&args, &burst) != ESP_OK) return;
        }
        burst_at = now + (int64_t)(BURST_LEAD_S * 1000000 + .5f);
        atomic_store(&pending, true);
        if (esp_timer_start_once_at(burst, burst_at) != ESP_OK) atomic_store(&pending, false);
        break;
    case EV_CLICK: case EV_CLAW: case EV_HOP:
        if (now >= next_click && pulse(e.id == EV_CLAW ? (int)(100 * e.strength + .5f) : 25, 6000, false))
            next_click = now + 83334;
        break;
    case EV_LAST: pulse(55, 9000, false); break;
    case EV_SQUEAK: pulse(40, 30000, false); break;
    case EV_SLURP: pulse(18, 60000, false); break;
    case EV_THUMP: case EV_KNOCK: case EV_GRAB: case EV_PAD: case EV_HEAP:
        if (e.id == EV_GRAB) e.strength = .7f;
        if (e.id == EV_PAD) e.strength = .55f;
        if (e.id == EV_HEAP) e.strength = .5f;
        pulse(45 + (int)(45 * e.strength + .5f), 18000 + (int)(27000 * e.strength), false);
        break;
    default: break;
    }
}
