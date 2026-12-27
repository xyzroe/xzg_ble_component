// Start, queue of advertisements, worker task, nearby devices. Stub: task P3
#include "ble_int.h"
#include "ble_scan.h"
#include "esp_timer.h"
static xzg_ble_config_t s_cfg;
const xzg_ble_config_t *ble_cfg(void) { return &s_cfg; }
uint32_t ble_now_ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }
esp_err_t xzg_ble_start(const xzg_ble_config_t *cfg)
{
    s_cfg = *cfg;
    return ESP_ERR_NOT_SUPPORTED;
}
