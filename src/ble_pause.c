/* xzg_ble_pause(): frees the heap of NimBLE (host and controller, 29-43 KB on ESP32) for a short job of the host such as TLS,
 * without esp_bt_mem_release() (that one is for good). The owner task stops and starts NimBLE, callers only ask and wait. */
#include "ble_pause.h"
#include "xzg_ble.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/semphr.h"

static const char *TAG = "ble_pause";
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
static bp_sm_t s_sm;
static TaskHandle_t s_owner;
static SemaphoreHandle_t s_done; /* given by the owner when it has stopped */

static uint32_t now_ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }

void ble_pause_owner(TaskHandle_t t)
{
    if (!s_done) s_done = xSemaphoreCreateBinary();
    portENTER_CRITICAL(&s_mux);
    s_owner = t;
    if (!t) s_sm = (bp_sm_t){0};
    portEXIT_CRITICAL(&s_mux);
}

bp_do_t ble_pause_poll(void)
{
    portENTER_CRITICAL(&s_mux);
    const bool timed_out = s_sm.req && (int32_t)(now_ms() - s_sm.until) >= 0;
    const bp_do_t d = bp_sm_step(&s_sm, now_ms());
    portEXIT_CRITICAL(&s_mux);
    if (timed_out) ESP_LOGW(TAG, "not resumed in time: resuming");
    return d;
}

void ble_pause_done(bool paused)
{
    portENTER_CRITICAL(&s_mux);
    s_sm.paused = paused;
    portEXIT_CRITICAL(&s_mux);
    ESP_LOGI(TAG, "%s, free %u, largest %u", paused ? "paused" : "resumed",
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
             (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    if (paused && s_done) xSemaphoreGive(s_done);
}

esp_err_t xzg_ble_pause(uint32_t max_ms, uint32_t wait_ms)
{
    portENTER_CRITICAL(&s_mux);
    const TaskHandle_t owner = s_owner;
    if (owner && owner != xTaskGetCurrentTaskHandle()) bp_sm_request(&s_sm, now_ms(), max_ms);
    const bool paused = s_sm.paused;
    portEXIT_CRITICAL(&s_mux);
    if (!owner) return ESP_ERR_INVALID_STATE;
    if (owner == xTaskGetCurrentTaskHandle()) return ESP_ERR_INVALID_STATE; /* would wait for itself */
    if (paused) return ESP_OK;
    xSemaphoreTake(s_done, 0); /* an old give */
    const uint32_t t0 = now_ms();
    while (!xzg_ble_paused()) {
        if (now_ms() - t0 >= (wait_ms ? wait_ms : 5000)) return ESP_ERR_TIMEOUT; /* the request stays: call xzg_ble_resume() */
        xSemaphoreTake(s_done, pdMS_TO_TICKS(100));
    }
    return ESP_OK;
}

void xzg_ble_resume(void)
{
    portENTER_CRITICAL(&s_mux);
    bp_sm_release(&s_sm);
    portEXIT_CRITICAL(&s_mux);
}

bool xzg_ble_paused(void)
{
    portENTER_CRITICAL(&s_mux);
    const bool p = s_sm.paused;
    portEXIT_CRITICAL(&s_mux);
    return p;
}
