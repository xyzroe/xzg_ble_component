#include <stddef.h>
#include <string.h>
#include "ble_props.h"

static const ble_prop_info_t PROPS[] = {
#define X(id, name, kind, dec, unit, cls, st, homed, flags) {name, unit, cls, homed, BLE_K_##kind, dec, BLE_ST_##st, flags},
    BLE_PROPS(X)
#undef X
};
static const char *const EVENTS[] = {
#define X(id, name) name,
    BLE_EVENTS(X)
#undef X
};

const ble_prop_info_t *ble_prop(uint8_t p) { return p && p < BLE_P_COUNT_ ? &PROPS[p - 1] : NULL; }
uint8_t ble_prop_find(const char *name)
{
    for (int i = 1; name && i < BLE_P_COUNT_; i++)
        if (!strcmp(PROPS[i - 1].name, name)) return i;
    return BLE_P_NONE;
}
const char *ble_event_name(int32_t raw) { return EVENTS[(raw & 0xFF) < BLE_EV_COUNT_ ? raw & 0xFF : BLE_EV_OTHER]; }
uint32_t ble_event_mask(uint8_t prop)
{
#define UPTO(a, b) (((2u << (b)) - 1) & ~((1u << (a)) - 1))
    const uint32_t other = 1u << BLE_EV_OTHER;
    switch (prop)
    {
    case BLE_P_BUTTON: return UPTO(BLE_EV_PRESS, BLE_EV_RELEASE) | other;
    case BLE_P_DIMMER: return UPTO(BLE_EV_PRESS, BLE_EV_RIGHT) | other; // the dimmer YLKG08YL can be pressed too
    case BLE_P_COMMAND: return UPTO(BLE_EV_OFF, BLE_EV_STEP_DOWN) | other;
    default: return 0;
    }
}
