// Thermometers with the firmware of atc1441 or pvvx, 181A. Layouts: README of pvvx/ATC_MiThermometer; encrypted ones: custom-components/ble_monitor (MIT)
#include <string.h>
#include "ble_parse.h"

// No model: the same packets come from LYWSD03MMC, MHO-C401, CGG1, CGDK2 and others. The flags of pvvx (reed switch input) are left out:
// nearly no device has the switch and the packet does not tell
static void put(ble_decoded_t *o, int32_t t, int32_t h, uint8_t bat)
{
    ble_put(o, BLE_P_TEMPERATURE, t);
    ble_put(o, BLE_P_HUMIDITY, h);
    ble_put(o, BLE_P_BATTERY, bat > 100 ? 100 : bat);
}

bool ble_dec_atc(const uint8_t *p, size_t n, const ble_in_t *in, ble_decoded_t *o)
{
    uint8_t mac[6];
    for (int i = 0; i < 6; i++) mac[i] = in->mac[5 - i];
    if (n == 13 && !memcmp(p, in->mac, 6)) // big endian
    {
        o->fmt = BLE_FMT_ATC;
        o->counter = p[12];
        put(o, (int16_t)(p[6] << 8 | p[7]) * 10, p[8] * 100, p[9]);
        ble_put(o, BLE_P_VOLTAGE, p[10] << 8 | p[11]);
        return true;
    }
    if (n == 15 && !memcmp(p, mac, 6)) // little endian
    {
        o->fmt = BLE_FMT_PVVX;
        o->counter = p[13];
        put(o, (int16_t)ble_u16(p + 6), ble_u16(p + 8), p[12]);
        ble_put(o, BLE_P_VOLTAGE, ble_u16(p + 10));
        return true;
    }
    if (n != 8 && n != 11) return false;
    // Encrypted: counter, 3 (atc1441) or 6 bytes (pvvx), tag. The nonce has the head of the AD structure
    const uint8_t head[] = {(uint8_t)(n + 3), 0x16, 0x1A, 0x18, p[0]};
    uint8_t nonce[11], d[6];
    o->fmt = n == 8 ? BLE_FMT_ATC : BLE_FMT_PVVX;
    o->counter = p[0];
    o->enc = BLE_ENC_NEED;
    if (!in->key) return true;
    memcpy(nonce, mac, 6);
    memcpy(nonce + 6, head, 5);
    o->enc = BLE_ENC_BAD;
    if (!ble_ccm_decrypt(in->key, nonce, sizeof(nonce), (const uint8_t *)"\x11", 1, p + 1, n - 5, p + n - 4, d)) return true;
    o->enc = BLE_ENC_OK;
    if (n == 8) put(o, d[0] * 50 - 4000, d[1] * 50, d[2] & 0x7F);
    else put(o, (int16_t)ble_u16(d), ble_u16(d + 2), d[4]);
    return true;
}
