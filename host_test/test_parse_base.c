// Dispatch, property table, JSON writer
#include "parse_test.h"
static void val(uint8_t prop, int32_t raw, const char *want)
{
    ble_out_t o = {0};
    ble_out_value(&o, prop, raw, "a\"b");
    t_count++;
    if (strcmp(o.p, want)) { t_fail++; printf("value %s, want %s\n", o.p, want); }
    free(o.p);
}
int main(void)
{
    for (int i = 1; i < BLE_P_COUNT_; i++) // names are unique, also those of HOMEd; HOMEd takes "_" as the number of a channel
    {
        assert(ble_prop_find(ble_prop(i)->name) == i && !strchr(ble_prop(i)->homed, '_'));
        for (int k = i + 1; k < BLE_P_COUNT_; k++) assert(strcmp(ble_prop(i)->homed, ble_prop(k)->homed));
        assert((ble_prop(i)->kind == BLE_K_EVENT) == (ble_event_mask(i) != 0));
    }
    assert(!ble_prop(0) && !ble_prop(BLE_P_COUNT_) && !ble_prop_find("x"));
    val(BLE_P_TEMPERATURE, 2140, "21.4");
    val(BLE_P_TEMPERATURE, -5, "-0.05");
    val(BLE_P_TEMPERATURE, 0, "0");
    val(BLE_P_ENERGY, INT32_MIN, "-2147483.648");
    val(BLE_P_BATTERY, 100, "100");
    val(BLE_P_MOTION, 1, "true");
    val(BLE_P_DIMMER, BLE_EVENT(BLE_EV_LEFT, 3), "\"rotate_left\"");
    val(BLE_P_BUTTON, 200, "\"other\"");
    val(BLE_P_TEXT, 0, "\"a\\\"b\"");
    val(BLE_P_TIMESTAMP, 1798358400, "\"2026-12-27T08:00:00Z\"");
    val(BLE_P_FIRMWARE, 0x010203, "\"1.2.3\"");
    val(BLE_P_FIRMWARE, 0x04010203, "\"4.1.2.3\"");
    CHECK("", "- 0 {}");
    CHECK("020106 0509 69544147", "itag 0 {}");
    ble_decoded_t r = {0};
    ble_put(&r, BLE_P_HUMIDITY, 1);
    ble_put(&r, BLE_P_HUMIDITY, 2);
    assert(r.v[1].inst == 2 && ble_put_text(&r, BLE_P_TEXT, "ok", 2) && !ble_put_text(&r, BLE_P_URL, "no", 2));
    ble_dev_t d = {.mac = {0xA4, 0xC1, 0x38, 1, 2, 3}, .id = "a4c138010203", .name = "Kitchen", .fmt = BLE_FMT_BTHOME, .enabled = true, .seen = true, .online = true, .rssi = -67, .n = 3,
                   .v = {{BLE_P_TEMPERATURE, 1, true, 2140}, {BLE_P_TEMPERATURE, 2, false, 0}, {BLE_P_BUTTON, 1, false, 0}}};
    ble_out_t o = {0};
    ble_out_state(&o, &d);
    assert(!strcmp(o.p, "{\"rssi\":-67,\"temperature\":21.4,\"temperature_2\":null,\"button\":\"idle\"}"));
    o.n = 0;
    ble_out_dev(&o, &d);
    printf("%s\n", o.p);
    free(o.p);
    return done("base");
}
