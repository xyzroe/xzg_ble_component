// Added devices: values, repeats, timeouts. Stub: task P3
#include "ble_int.h"
ble_dev_t *ble_dev_at(int i) { return NULL; }
ble_dev_t *ble_dev_find(const uint8_t mac[6]) { return NULL; }
bool xzg_ble_get(const uint8_t mac[6], uint8_t prop, uint8_t inst, int32_t *raw, uint32_t *age_s) { return false; }
int xzg_ble_online(void) { return 0; }
