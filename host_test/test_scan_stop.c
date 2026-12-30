// Teardown order and mode switch of src/ble_scan.c against recording fakes: sh host_test/run_scan_stop.sh
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "ble_scan.h"
#include "scan_fakes.h"

struct ble_hs_cfg_s ble_hs_cfg;
int ble_store_util_status_rr(void *a, void *b) { (void)a; (void)b; return 0; }
static char s_log[1024];
static void rec(const char *s) { strcat(s_log, s); strcat(s_log, " "); }
static int s_disc_active, s_disc_busy_polls, s_ctrl_enabled, s_disc_starts, s_last_passive;

int heap_caps_get_free_size(int c) { (void)c; return 100000; }
int heap_caps_get_largest_free_block(int c) { (void)c; return 100000; }
int64_t esp_timer_get_time(void) { return 0; }
const char *esp_err_to_name(esp_err_t e) { (void)e; return "e"; }
esp_err_t esp_bt_mem_release(esp_bt_mode_t m) { (void)m; return ESP_OK; }
esp_err_t esp_bt_controller_disable(void) { rec("ctrl_disable"); if (!s_ctrl_enabled) return ESP_ERR_INVALID_STATE; s_ctrl_enabled = 0; return ESP_OK; }
esp_err_t esp_bt_controller_deinit(void) { rec("ctrl_deinit"); return s_ctrl_enabled ? ESP_ERR_INVALID_STATE : ESP_OK; }
esp_err_t nimble_port_init(void) { rec("init"); s_ctrl_enabled = 1; return ESP_OK; }
esp_err_t nimble_port_deinit(void) { rec("port_deinit"); return ESP_OK; }
esp_err_t esp_nimble_deinit(void) { rec(s_ctrl_enabled ? "host_deinit_WHILE_CTRL_ON" : "host_deinit"); return ESP_OK; }
int nimble_port_stop(void) { rec("host_stop"); return 0; }
void nimble_port_run(void) {}
void nimble_port_freertos_init(void (*fn)(void *)) { (void)fn; ble_hs_cfg.sync_cb(); }
void nimble_port_freertos_deinit(void) {}
int ble_hs_id_infer_auto(int p, uint8_t *t) { (void)p; *t = 0; return 0; }
int ble_gap_disc(uint8_t o, int32_t d, const struct ble_gap_disc_params *p, ble_gap_event_fn *cb, void *a)
{ (void)o; (void)d; (void)cb; (void)a; s_disc_active = 1; s_disc_starts++; s_last_passive = p->passive; return 0; }
int ble_gap_disc_cancel(void) { rec("disc_cancel"); return 0; }
int ble_gap_disc_active(void) { if (s_disc_busy_polls) { s_disc_busy_polls--; return 1; } s_disc_active = 0; return 0; }
SemaphoreHandle_t xSemaphoreCreateBinary(void) { static int x; return &x; }
BaseType_t xSemaphoreTake(SemaphoreHandle_t s, int t) { (void)s; (void)t; return pdTRUE; }
BaseType_t xSemaphoreGive(SemaphoreHandle_t s) { (void)s; return pdTRUE; }
static int s_delays;
void vTaskDelay(int t) { (void)t; s_delays++; }

void ble_store_config_init(void) {}
static void on_adv(const bf_adv_t *a, uint8_t n, void *u) { (void)a; (void)n; (void)u; }

int main(void)
{
    ble_scan_cfg_t c = {0};
    c.on_adv = on_adv;
    for (int round = 0; round < 3; round++) {   /* stop + start again (pause/resume) */
        s_log[0] = 0;
        assert(ble_scan_start(&c) == ESP_OK && ble_scan_is_running());
        s_log[0] = 0;
        s_disc_busy_polls = 3; s_delays = 0;
        assert(ble_scan_stop() == ESP_OK && !ble_scan_is_running());
        printf("stop: %s\n", s_log);
        /* discovery cancelled and waited for, host stopped, controller off before the host is freed */
        assert(!strcmp(s_log, "disc_cancel host_stop ctrl_disable host_deinit ctrl_deinit "));
        assert(s_delays == 3);
    }
    /* discovery that never reports done: bounded wait */
    assert(ble_scan_start(&c) == ESP_OK);
    s_disc_busy_polls = 1000000; s_delays = 0;
    assert(ble_scan_stop() == ESP_OK);
    assert(s_delays <= 30);
    s_disc_busy_polls = 0;
    /* controller not enabled: falls back to the stock nimble_port_deinit */
    assert(ble_scan_start(&c) == ESP_OK);
    s_ctrl_enabled = 0; s_log[0] = 0;
    assert(ble_scan_stop() == ESP_OK);
    assert(strstr(s_log, "port_deinit") && !strstr(s_log, "host_deinit"));
    /* mode switch: discovery restart only, repeated same mode ignored */
    assert(ble_scan_start(&c) == ESP_OK);
    s_log[0] = 0; s_disc_starts = 0;
    assert(ble_scan_set_active(true) == ESP_OK);
    assert(s_disc_starts == 1 && s_last_passive == 0 && !strstr(s_log, "host_stop") && !strstr(s_log, "init"));
    assert(ble_scan_set_active(true) == ESP_OK && s_disc_starts == 1);
    assert(ble_scan_set_active(false) == ESP_OK && s_disc_starts == 2 && s_last_passive == 1);
    assert(ble_scan_is_running());
    ble_scan_stop();
    puts("scan_stop: OK");
    return 0;
}
