// Topics <base>/ble/... Stub: task P4
#include "ble_disc.h"
static const ble_mqtt_io_t *s_io;
void ble_mqtt_set_io(const ble_mqtt_io_t *io) { s_io = io; }
const ble_mqtt_io_t *ble_mqtt_io(void) { return s_io; }
void ble_mqtt_on_connect(void) {}
void ble_mqtt_on_ha_birth(void) {}
void ble_mqtt_due(ble_dev_t *d, uint8_t what) {}
void ble_mqtt_event(const ble_dev_t *d, const ble_slot_t *v) {}
bool ble_mqtt_gone(ble_dev_t *d) { return true; }
void ble_mqtt_tick(void) {}
