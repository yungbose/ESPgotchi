/* Hearts survive a power cut. One small record in NVS, written only when something changed. */
#include "lebu_device.h"
#include "esp_log.h"
#include "nvs.h"
#define SPACE "lebu"
#define KEY "care"

bool store_load(care_t *c)
{
    uint8_t b[CARE_BYTES];
    size_t n = sizeof b;
    nvs_handle_t h;
    bool ok = false;
    if (nvs_open(SPACE, NVS_READONLY, &h) == ESP_OK) { ok = nvs_get_blob(h, KEY, b, &n) == ESP_OK; nvs_close(h); }
    return ok ? care_unpack(c, b, n) : (care_init(c), false);
}
bool store_save(const care_t *c)
{
    uint8_t b[CARE_BYTES];
    nvs_handle_t h;
    care_pack(c, b);
    esp_err_t e = nvs_open(SPACE, NVS_READWRITE, &h);
    if (e != ESP_OK) { ESP_LOGW("lebu_store", "cannot open storage: %s", esp_err_to_name(e)); return false; }
    e = nvs_set_blob(h, KEY, b, sizeof b);
    if (e == ESP_OK) e = nvs_commit(h);
    nvs_close(h);
    if (e != ESP_OK) ESP_LOGW("lebu_store", "hearts not saved: %s", esp_err_to_name(e));
    return e == ESP_OK;
}
