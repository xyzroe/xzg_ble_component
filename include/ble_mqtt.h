#pragma once
// MQTT topics <base>/ble/... and discovery (Home Assistant, HOMEd) of the parser. Contract: docs/BLE_INTERFACES.md
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif

// The host's MQTT client and discovery settings. Called from the worker task. The settings are read live (about once per second):
// a changed switch or prefix clears / sends the configs again. Nothing is subscribed.
typedef struct {
    int (*pub)(const char *topic, const char *data, int len, int qos, int retain); // < 0 = failed / not connected
    const char *(*base)(void);        // base topic, e.g. "XZG"; <base>/status (online / offline) is published by the host
    const char *(*device_id)(void);   // "XZG-1A2B", the Home Assistant identifier of the gateway
    bool (*ha_enabled)(void);
    const char *(*ha_prefix)(void);   // "homeassistant"
    bool (*homed_enabled)(void);
    const char *(*homed_prefix)(void);// "homed"
} ble_mqtt_io_t;
void ble_mqtt_set_io(const ble_mqtt_io_t *io); // before xzg_ble_start(); pointer is kept

// Only set a flag: call them from the MQTT event handler.
void ble_mqtt_on_connect(void);  // every (re)connect: availability, states, discovery
void ble_mqtt_on_ha_birth(void); // <ha prefix>/status = "online": Home Assistant configs again

// The parser does not run in this mode of the host: its devices in <root>/devices.json become "offline" (retained), so that no frozen
// values stay. Any task, connected, after ble_mqtt_set_io(). false = not everything was sent, call it again after the next connect.
bool ble_mqtt_offline(const char *root);

#ifdef __cplusplus
}
#endif
