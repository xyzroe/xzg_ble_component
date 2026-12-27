// iBeacon and Eddystone (https://github.com/google/eddystone). Presence comes from the core
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "ble_parse.h"

static uint16_t be16(const uint8_t *p) { return p[0] << 8 | p[1]; }
static uint32_t be32(const uint8_t *p) { return (uint32_t)be16(p) << 16 | be16(p + 2); }
static char *hex(char *s, const uint8_t *p, size_t n)
{
    for (; n--; p++)
    {
        *s++ = "0123456789abcdef"[*p >> 4];
        *s++ = "0123456789abcdef"[*p & 15];
    }
    return s;
}

bool ble_dec_ibeacon(const uint8_t *p, size_t n, const ble_in_t *in, ble_decoded_t *out)
{
    static const uint8_t GROUP[] = {4, 2, 2, 2, 6};
    char s[36], *e = s;
    if (n < 23 || p[0] != 0x02 || p[1] != 0x15) return false;
    const uint8_t *u = p + 2;
    for (size_t i = 0; i < sizeof(GROUP); u += GROUP[i++])
    {
        if (i) *e++ = '-';
        e = hex(e, u, GROUP[i]);
    }
    const int8_t tx = p[22]; // at 1 m
    out->fmt = BLE_FMT_IBEACON;
    ble_put_text(out, BLE_P_UUID, s, e - s);
    ble_put(out, BLE_P_MAJOR, be16(p + 18));
    ble_put(out, BLE_P_MINOR, be16(p + 20));
    ble_put(out, BLE_P_TX_POWER, tx);
    if (tx < 0 && in->rssi < 0) // the usual estimate for iBeacons (Radius Networks), cm are more than it can do
    {
        const float r = (float)in->rssi / tx, m = r < 1 ? powf(r, 10) : 0.89976f * powf(r, 7.7095f) + 0.111f;
        ble_put(out, BLE_P_DISTANCE, lroundf(fminf(m, 400) * 100) * 10);
    }
    return true;
}

static size_t url(const uint8_t *p, size_t n, char *s, size_t cap) // 0 = not valid
{
    static const char *const SCHEME[] = {"http://www.", "https://www.", "http://", "https://"};
    static const char *const END[] = {".com", ".org", ".edu", ".net", ".info", ".biz", ".gov"};
    if (n < 2 || p[0] > 3) return 0;
    size_t len = snprintf(s, cap, "%s", SCHEME[p[0]]);
    for (size_t i = 1; i < n && len < cap - 1; i++) // too long: cut
    {
        if (p[i] < 14) len += snprintf(s + len, cap - len, "%s%s", END[p[i] % 7], p[i] < 7 ? "/" : "");
        else if (p[i] > 0x20 && p[i] < 0x7F) s[len++] = p[i];
        else return 0;
    }
    return len < cap ? len : cap - 1;
}

bool ble_dec_eddystone(const uint8_t *p, size_t n, const ble_in_t *in, ble_decoded_t *out)
{
    char s[BLE_TEXT_BYTES], *e;
    size_t l;
    if (n < 2) return false;
    switch (p[0])
    {
    case 0x00: // UID: namespace, instance
        if (n < 18) return false;
        e = hex(s, p + 2, 10);
        *e++ = '-';
        e = hex(e, p + 12, 6);
        ble_put_text(out, BLE_P_UUID, s, e - s);
        break;
    case 0x10: // URL
        if ((l = url(p + 2, n - 2, s, sizeof(s)))) ble_put_text(out, BLE_P_URL, s, l);
        break;
    case 0x20: // TLM; version 1 is encrypted: only its owner can read it
        out->fmt = BLE_FMT_EDDYSTONE;
        if (p[1] || n < 14) return true;
        if (be16(p + 2)) ble_put(out, BLE_P_VOLTAGE, be16(p + 2)); // 0 = not a battery
        if (be16(p + 4) != 0x8000) ble_put(out, BLE_P_TEMPERATURE, lroundf((int16_t)be16(p + 4) * 100 / 256.0f));
        if (be32(p + 6) <= INT32_MAX) ble_put(out, BLE_P_ADV_COUNT, be32(p + 6));
        if (be32(p + 10) <= INT32_MAX) ble_put(out, BLE_P_UPTIME, be32(p + 10));
        return true;
    case 0x30: break; // EID: changes all the time, no value
    default: return false;
    }
    out->fmt = BLE_FMT_EDDYSTONE;
    ble_put(out, BLE_P_TX_POWER, (int8_t)p[1]); // at 0 m
    return true;
}
