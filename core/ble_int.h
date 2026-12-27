#pragma once
// Internal interfaces. Everything here runs in one task (the worker, core/ble_task.c): no locks, except where noted.
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "ble_parse.h"
#include "xzg_ble.h"

#ifndef CONFIG_XZG_BLE_PARSE_MAX_DEV
#define CONFIG_XZG_BLE_PARSE_MAX_DEV 32
#endif
#define BLE_EVENT_MS 1000 // an event is shown in the state this long, then "idle"

// Slot of a value. known = has a value since the start (an event: is shown now)
typedef struct { uint8_t prop, inst; bool known; int32_t raw; } ble_slot_t;

typedef struct {
    // stored in devices.json
    uint8_t mac[6];
    char id[BLE_ID_BYTES], name[BLE_NAME_BYTES], model[20];
    uint8_t fmt;                     // ble_fmt_t, follows the last decoded packet
    bool enabled, has_key, gone;     // gone = deleted, kept until ble_mqtt_gone() is true
    uint8_t key[BLE_KEY_BYTES];
    ble_body_t body;
    uint8_t n;                       // slots; also stored (prop, inst), only grows: the entities stay after a restart
    ble_slot_t v[BLE_VALUES_MAX];
    // since the start
    bool seen, online;               // offline is decided avail_min after the start or the last packet
    uint8_t enc;                     // ble_enc_t
    int8_t rssi;
    uint32_t seen_ms, off_ms, event_ms; // last packet; when the motion / the shown event ends, 0 = never
    int32_t counter;
    char text[BLE_TEXT_BYTES];
    // used by mqtt/ only
    uint8_t ha, homed, due;
    uint32_t pub_ms;
} ble_dev_t;

// ---- table (core/ble_dev.c) ----
ble_dev_t *ble_dev_at(int i);              // NULL = end; also the gone ones
ble_dev_t *ble_dev_find(const uint8_t mac[6]); // not the gone ones

// ---- store (core/ble_store.c) ----
enum { BLE_DISC_HA = 1, BLE_DISC_HOMED = 2 }; // configs were announced and are not cleared yet, over a restart too
uint8_t ble_store_disc(void);
void ble_store_set_disc(uint8_t bits);     // written at once when changed

// ---- settings (core/ble_task.c) ----
const xzg_ble_config_t *ble_cfg(void);
uint32_t ble_now_ms(void);                 // host_test has its own

// ---- MQTT (mqtt/ble_mqtt.c), called by the core ----
enum { BLE_DUE_STATE = 1, BLE_DUE_NOW = 2, BLE_DUE_AVAIL = 4, BLE_DUE_CONFIG = 8 };
void ble_mqtt_due(ble_dev_t *d, uint8_t what); // STATE: when pub_s allows, STATE | NOW: at once (on/off, event shown or over),
                                               // AVAIL: online changed, CONFIG: new slot, name, model, enabled
void ble_mqtt_event(const ble_dev_t *d, const ble_slot_t *v); // sent at once; dropped without a connection
bool ble_mqtt_gone(ble_dev_t *d);          // clears configs, state and availability of a deleted device; true = done, forget it
bool ble_mqtt_dev_offline(const ble_dev_t *d); // for ble_mqtt_offline(), the parser does not run
void ble_mqtt_tick(void);                  // about every 100 ms

// ---- JSON writer (core/ble_out.c), any task ----
typedef struct { char *p; size_t n, cap; bool fail; } ble_out_t; // fail = no memory; free(p)
void ble_out_raw(ble_out_t *o, const char *s);
void ble_out_str(ble_out_t *o, const char *s);           // quoted + escaped
void ble_out_fmt(ble_out_t *o, const char *fmt, ...) __attribute__((format(printf, 2, 3))); // < 128 bytes
void ble_out_key(ble_out_t *o, uint8_t prop, uint8_t inst);           // "temperature" or "temperature_2", quoted
void ble_out_value(ble_out_t *o, uint8_t prop, int32_t raw, const char *text); // 21.4  true  "press"  "2026-12-27T08:00:00Z"
void ble_out_state(ble_out_t *o, const ble_dev_t *d);    // T/ble/<id>/state
void ble_out_vals(ble_out_t *o, const ble_slot_t *v, int n, const char *text); // web: [{"p":"temperature","i":1,"k":"num","v":21.4,"u":"°C"}]
void ble_out_dev(ble_out_t *o, const ble_dev_t *d);      // one device for the web, never the key
void ble_mac_str(char out[18], const uint8_t mac[6]);
