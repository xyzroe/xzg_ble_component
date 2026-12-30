#pragma once
/* Fakes for host-testing src/ble_scan.c: every NimBLE / controller call is recorded in order. */
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
#define SOC_BT_CLASSIC_SUPPORTED 1
#define MALLOC_CAP_INTERNAL 1
#define MALLOC_CAP_8BIT 2
static inline void fake_log(const char *t, ...) { (void)t; }
#define ESP_LOGE(t, ...) fake_log(t, __VA_ARGS__)
#define ESP_LOGW(t, ...) fake_log(t, __VA_ARGS__)
#define ESP_LOGI(t, ...) fake_log(t, __VA_ARGS__)
#ifndef ESP_ERR_TIMEOUT
#define ESP_ERR_TIMEOUT 0x107
#endif
#define CONFIG_XZG_BLE_LOW_HEAP 1
#define CONFIG_XZG_BLE_LOW_BLOCK 1
typedef enum { ESP_BT_MODE_BLE = 1, ESP_BT_MODE_CLASSIC_BT = 2, ESP_BT_MODE_BTDM = 3 } esp_bt_mode_t;
typedef void *SemaphoreHandle_t;
typedef int BaseType_t;
#define pdTRUE 1
#define pdMS_TO_TICKS(x) (x)
#define BLE_HS_FOREVER 0x7fffffff
#define BLE_HS_EALREADY 2
#define BLE_HS_EBUSY 15
#define BLE_HS_IO_NO_INPUT_OUTPUT 3
#define BLE_SM_PAIR_KEY_DIST_ENC 1
#define BLE_SM_PAIR_KEY_DIST_ID 2
#define BLE_GAP_EVENT_DISC 7
struct ble_gap_disc_params { uint16_t itvl, window; uint8_t filter_policy, limited, passive, filter_duplicates; };
typedef struct { uint8_t type; uint8_t val[6]; } ble_addr_t;
struct ble_gap_disc_desc { ble_addr_t addr; int8_t rssi; uint8_t length_data; const uint8_t *data; };
struct ble_gap_event { int type; struct ble_gap_disc_desc disc; };
typedef int ble_gap_event_fn(struct ble_gap_event *, void *);
struct ble_hs_cfg_s { int sm_io_cap, sm_bonding, sm_sc, sm_our_key_dist, sm_their_key_dist;
    void *store_status_cb; void (*sync_cb)(void); void (*reset_cb)(int); };
extern struct ble_hs_cfg_s ble_hs_cfg;
int ble_store_util_status_rr(void *, void *);
int heap_caps_get_free_size(int);
int heap_caps_get_largest_free_block(int);
int64_t esp_timer_get_time(void);
const char *esp_err_to_name(esp_err_t);
esp_err_t esp_bt_mem_release(esp_bt_mode_t);
esp_err_t esp_bt_controller_disable(void);
esp_err_t esp_bt_controller_deinit(void);
esp_err_t nimble_port_init(void);
esp_err_t nimble_port_deinit(void);
esp_err_t esp_nimble_deinit(void);
int nimble_port_stop(void);
void nimble_port_run(void);
void nimble_port_freertos_init(void (*fn)(void *));
void nimble_port_freertos_deinit(void);
int ble_hs_id_infer_auto(int, uint8_t *);
int ble_gap_disc(uint8_t, int32_t, const struct ble_gap_disc_params *, ble_gap_event_fn *, void *);
int ble_gap_disc_cancel(void);
int ble_gap_disc_active(void);
SemaphoreHandle_t xSemaphoreCreateBinary(void);
BaseType_t xSemaphoreTake(SemaphoreHandle_t, int);
BaseType_t xSemaphoreGive(SemaphoreHandle_t);
void vTaskDelay(int);
