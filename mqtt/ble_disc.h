#pragma once
#include "../core/ble_int.h"
#include "ble_mqtt.h"
// Pure text builders of the discovery configs (golden files in host_test/golden)
typedef struct { const char *base, *id; } ble_disc_ctx_t; // "XZG", "XZG-1A2B"
void ble_ha_dev(ble_out_t *o, const ble_dev_t *d, const ble_disc_ctx_t *c);    // <ha>/device/<id>-ble_<mac>/config
void ble_homed_dev(ble_out_t *o, const ble_dev_t *d, const ble_disc_ctx_t *c); // <homed>/custom/ble_<id in lower case>_<mac>
// Queue, called by ble_mqtt.c in the worker task
void ble_disc_connected(void);
void ble_disc_birth(void);
bool ble_disc_gone(ble_dev_t *d);
void ble_disc_tick(void);
const ble_mqtt_io_t *ble_mqtt_io(void);
