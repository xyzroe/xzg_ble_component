// Start, queue of advertisements, worker task
#include <stdlib.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "ble_core.h"
#include "ble_scan.h"
#include "ble_pause.h"

static const char *TAG = "ble";
#define QLEN 24
#define TICK_MS 100

typedef struct { void (*fn)(void *); void *arg; SemaphoreHandle_t sem; } job_t;
typedef struct {
    bool job;
    union { bf_adv_t adv; job_t j; };
} msg_t;

static xzg_ble_config_t s_cfg;
static char s_root[64];
static QueueHandle_t s_q;
static TaskHandle_t s_task;
static ble_scan_cfg_t s_sc; // kept for the start after a pause
static bool s_pause_scan;  // the scan ran when the pause began
static volatile bool s_started;
static bool s_running, s_search, s_active; // wanted and present kind of scan
static const char *s_err;
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;

const xzg_ble_config_t *ble_cfg(void) { return &s_cfg; }
uint32_t ble_now_ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }
void ble_lock(void) { portENTER_CRITICAL(&s_mux); }
void ble_unlock(void) { portEXIT_CRITICAL(&s_mux); }
bool ble_started(void) { return s_started; }
bool ble_running(void) { return s_running; }
const char *ble_scan_err(void) { return s_err; }
void ble_scan_search(bool on) { s_search = on; }

static void on_adv(const bf_adv_t *b, uint8_t n, void *user) // NimBLE host task
{
    for (int i = 0; i < n; i++)
    {
        if (uxQueueSpacesAvailable(s_q) < 4) return; // room for commands
        const msg_t m = {.adv = b[i]};
        xQueueSend(s_q, &m, 0);
    }
}

static void scan_mode(void)
{
    static bool stopped; // changing the kind failed, no scan now: change again until it works
    if (!s_running || (!stopped && s_search == s_active)) return;
    s_active = !s_active;
    stopped = ble_scan_set_active(s_active) != ESP_OK;
    s_err = stopped ? "scan" : NULL;
}

// xzg_ble_pause(): NimBLE off (its heap is free), the devices keep their values and stay online; worker only
static void pause_step(void)
{
    const bp_do_t d = ble_pause_poll();
    if (d == BP_STOP)
    {
        s_pause_scan = s_running;
        if (s_running) ble_scan_stop();
        s_running = false;
        ble_pause_done(true);
    }
    else if (d == BP_START)
    {
        if (s_pause_scan)
        {
            s_sc.active = s_active;
            const esp_err_t e = ble_scan_start(&s_sc);
            s_running = e == ESP_OK;
            s_err = e == ESP_OK ? NULL : e == ESP_ERR_NO_MEM ? "noMem" : "scan";
            if (e != ESP_OK) ESP_LOGE(TAG, "scan after pause: %s", esp_err_to_name(e));
        }
        ble_heap_low_restart();
        ble_pause_done(false);
    }
}

static void check_heap(void)
{
    if (!s_running || !ble_heap_low()) return;
    s_running = false;
    s_err = "noMem";
    ble_pause_owner(NULL); // gone until the restart: a pause has nothing to free
    ble_scan_give_up();
    ble_dev_all_offline();
}

static void worker(void *arg)
{
    uint32_t last = ble_now_ms(), heap = last;
    for (;;)
    {
        msg_t m;
        const uint32_t past = ble_now_ms() - last;
        if (xQueueReceive(s_q, &m, past < TICK_MS ? pdMS_TO_TICKS(TICK_MS - past) + 1 : 0) == pdTRUE)
        {
            if (m.job)
            {
                m.j.fn(m.j.arg);
                xSemaphoreGive(m.j.sem);
            }
            else
            {
                uint8_t mac[6];
                for (int i = 0; i < 6; i++) mac[i] = m.adv.addr >> (40 - 8 * i);
                ble_adv_count++;
                ble_dev_adv(mac, m.adv.rssi, m.adv.data, m.adv.len);
            }
        }
        if (ble_now_ms() - last < TICK_MS) continue;
        last = ble_now_ms();
        ble_dev_tick();
        ble_store_tick();
        ble_cmd_tick();
        pause_step();
        scan_mode();
        if (last - heap < 1000) continue;
        heap = last;
        check_heap();
    }
}

esp_err_t ble_run(void (*fn)(void *), void *arg)
{
    if (!s_started || xTaskGetCurrentTaskHandle() == s_task) return ESP_ERR_INVALID_STATE; // from a callback: would wait for itself
    msg_t m = {.job = true, .j = {fn, arg, xSemaphoreCreateBinary()}};
    if (!m.j.sem) return ESP_ERR_NO_MEM;
    const bool ok = xQueueSend(s_q, &m, pdMS_TO_TICKS(2000)) == pdTRUE;
    if (ok) xSemaphoreTake(m.j.sem, portMAX_DELAY);
    vSemaphoreDelete(m.j.sem);
    return ok ? ESP_OK : ESP_ERR_NO_MEM;
}

esp_err_t xzg_ble_start(const xzg_ble_config_t *cfg)
{
    if (!cfg) return ESP_ERR_INVALID_ARG;
    if (s_q || ble_scan_is_running()) return ESP_ERR_INVALID_STATE;
    const size_t heap = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    s_cfg = *cfg;
    if (cfg->root) strlcpy(s_root, cfg->root, sizeof(s_root));
    s_cfg.root = cfg->root ? s_root : NULL;
    if (!(s_q = xQueueCreate(QLEN, sizeof(msg_t)))) return ESP_ERR_NO_MEM;
    ble_store_load(cfg->root);
    ble_cmd_reset();

    esp_err_t e = ESP_OK;
    if (heap < CONFIG_XZG_BLE_MIN_FREE_HEAP)
    {
        ESP_LOGE(TAG, "no scan: %u bytes of free heap, %d needed", (unsigned)heap, CONFIG_XZG_BLE_MIN_FREE_HEAP);
        s_err = "noMem";
        e = ESP_ERR_NO_MEM;
    }
    else
    {
        ble_scan_cfg_t sc = BLE_SCAN_CFG_DEFAULT();
        const uint32_t si = cfg->scan_interval_ms ? cfg->scan_interval_ms : 100, sw = cfg->scan_window_ms ? cfg->scan_window_ms : 50;
        sc.scan_interval = si * 1000 / 625;
        sc.scan_window = (sw < si ? sw : si) * 1000 / 625;
        sc.filter.rssi_min = cfg->rssi_min ? cfg->rssi_min : -127;
        sc.filter.dedupe_ms = 1000; // below REPEAT_MS in ble_dev.c
        sc.filter.batch_max = 1;    // a button must not wait for the next advertisement of somebody
        sc.on_adv = on_adv;
        s_sc = sc;
        e = ble_scan_start(&sc);
        s_running = e == ESP_OK;
        if (e != ESP_OK)
        {
            ESP_LOGE(TAG, "scan: %s", esp_err_to_name(e));
            s_err = e == ESP_ERR_NO_MEM ? "noMem" : "scan";
        }
    }
    if (xTaskCreate(worker, "xzg_ble", CONFIG_XZG_BLE_PARSE_TASK_STACK, NULL, CONFIG_XZG_BLE_PARSE_TASK_PRIO, &s_task) != pdPASS)
    {
        if (s_running) ble_scan_stop();
        s_running = false;
        vQueueDelete(s_q);
        s_q = NULL;
        return ESP_ERR_NO_MEM;
    }
    s_started = true;
    if (s_running) ble_pause_owner(s_task); // a parser that never scanned holds no heap of NimBLE: nothing to pause
    ESP_LOGI(TAG, "%d devices, heap %u -> %u", ble_dev_count(false), (unsigned)heap, (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    return e;
}
