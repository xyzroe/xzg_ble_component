#pragma once
// xzg_ble_component: Bluetooth LE for ESP-IDF (NimBLE). Two uses, one at a time: the ESPHome proxy (xzg_ble_proxy.h) or the parser
// on the device (this file, CONFIG_XZG_BLE_PARSE). The component owns no MQTT client, web server or settings: the host passes them in.
// Topics, JSON formats, commands: docs/BLE_INTERFACES.md
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "ble_props.h"
#include "esp_err.h"
#ifdef __cplusplus
extern "C" {
#endif

// Neither the proxy nor the parser is wanted: gives the memory of the Bluetooth controller back to the heap (about 100 KB on ESP32),
// until the next restart. ESP_ERR_INVALID_STATE = Bluetooth runs.
esp_err_t xzg_ble_release_memory(void);

// Short pause of Bluetooth (proxy or parser, whichever runs) for a job that needs the heap, e.g. TLS on a board without PSRAM.
// NimBLE host and controller are stopped, which gives their heap back (not the static memory, unlike xzg_ble_release_memory()):
// the scan stops, GATT links are dropped (Home Assistant gets "disconnected") and the proxy closes its API clients, which
// connect again after the resume. The values of the parser are kept, devices are not set offline.
// Every ESP_OK and ESP_ERR_TIMEOUT needs one xzg_ble_resume(); nested pauses are counted. Bluetooth starts again when the last
// one resumes, or by itself max_ms after the latest pause (0 = 120 s) even without the resume.
// Waits until Bluetooth is stopped, at most wait_ms (0 = 5 s). ESP_OK = stopped; ESP_ERR_TIMEOUT = not yet, still asked for;
// ESP_ERR_INVALID_STATE = Bluetooth does not run (nothing to free, no resume needed) or called from the component's own task.
esp_err_t xzg_ble_pause(uint32_t max_ms, uint32_t wait_ms);
void xzg_ble_resume(void);
bool xzg_ble_paused(void); // stopped by xzg_ble_pause() right now

#define BLE_NAME_BYTES 64  // name of a device in UTF-8, with the final zero
#define BLE_ID_BYTES 13    // "a4c138010203": MAC without colons, lower case
#define BLE_TEXT_BYTES 48  // text value, with the final zero
#define BLE_JSON_MAX 1024  // longest request

// A new value or an event of an added and enabled device
typedef struct {
    const uint8_t *mac;    // 6 bytes, as printed
    const char *id, *name;
    uint8_t prop, inst;    // ble_prop_t; 1, or 2.. for the second value of the same kind in one advertisement
    int32_t raw;           // see ble_kind_t; number = raw / 10^dec
    const char *text;      // BLE_K_TEXT, else NULL
} ble_change_t;

// Scan times and rssi_min have the meaning they have in xzg_ble_proxy_config_t.
typedef struct {
    const char *root;          // directory of devices.json, "/persist/ble" (created when missing); NULL = nothing is stored
    uint16_t scan_interval_ms; // 0 = 100
    uint16_t scan_window_ms;   // 0 = 50
    int8_t rssi_min;           // 0 = off
    uint16_t avail_min;        // minutes without an advertisement until a device is offline, 0 = 30
    uint16_t pub_s;            // shortest time between two states of one device, 0 = every change. Events and on/off values do not wait
    // All callbacks run in the worker task of the component and must not block or call xzg_ble_command().
    void (*notify)(const char *event, const char *json); // browser stream (SSE): "ble_status", "ble_dev"
    void (*change)(const ble_change_t *c);               // every changed value and every event, also without MQTT (automations)
} xzg_ble_config_t;

// Starts NimBLE, the scan and the worker task. Call once, instead of xzg_ble_proxy_start(). The struct and the string are copied.
// ESP_ERR_NO_MEM: less free heap than CONFIG_XZG_BLE_MIN_FREE_HEAP; the devices can still be listed and edited.
// Short of memory later (CONFIG_XZG_BLE_LOW_HEAP, _LOW_BLOCK): the scan stops until the next restart, status "err":"noMem", devices offline.
// ESP_ERR_NOT_SUPPORTED: built without CONFIG_XZG_BLE_PARSE.
esp_err_t xzg_ble_start(const xzg_ble_config_t *cfg);

// Last value, any task. false = no such device or no value since the start. age_s: since the last advertisement, may be NULL
bool xzg_ble_get(const uint8_t mac[6], uint8_t prop, uint8_t inst, int32_t *raw, uint32_t *age_s);
int xzg_ble_online(void); // devices added and online

typedef struct {
    char *json;         // malloc'd, free with xzg_ble_reply_free(); NULL = no memory
    const char *reason; // NULL = done, else a static error reason ("notFound", ...)
} ble_reply_t;
// One command layer. Read: status devices nearby. Change: add set delete. json need not be zero terminated. Waits for the result,
// so not from a callback of this component. ESP_ERR_INVALID_STATE = xzg_ble_start() was not called.
esp_err_t xzg_ble_command(const char *name, const char *json, int len, ble_reply_t *reply);
void xzg_ble_reply_free(ble_reply_t *reply);

// Backup, with keys. Work on <root>/devices.json, also when the parser does not run (then restart after an import).
char *xzg_ble_export(const char *root);                        // malloc'd JSON; NULL = no devices
esp_err_t xzg_ble_import(const char *root, const char *json);  // NULL = delete all. ESP_ERR_INVALID_ARG: nothing changed

#ifdef __cplusplus
}
#endif
