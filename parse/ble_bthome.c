// BTHome v2 and v1, also encrypted: https://bthome.io/format/. Lengths and factors checked against bthome-ble (MIT)
#include <math.h>
#include <string.h>
#include "ble_parse.h"

enum { F_UINT, F_INT, F_FLOAT, F_TEXT, F_RAW, F_TIME }; // data formats, numbers of v1
#define S 0x80  // signed
#define VAR 0   // a length byte follows
#define LB 0    // special factor: pounds

// Index = object id. mul: raw value of the object -> raw value of the property (10^dec): > 0 times, < 0 divided by, LB
static const struct { uint8_t prop, len; int16_t mul; } OBJ[] = {
#define O(id, prop, len, mul) [id] = {BLE_P_##prop, len, mul}
    O(0x01, BATTERY, 1, 1), O(0x02, TEMPERATURE, 2 | S, 1), O(0x03, HUMIDITY, 2, 1), O(0x04, PRESSURE, 3, 1),
    O(0x05, ILLUMINANCE, 3, 1), O(0x06, WEIGHT, 2, 1), O(0x07, WEIGHT, 2, LB), O(0x08, DEW_POINT, 2 | S, 1),
    O(0x09, COUNT, 1, 1), O(0x0A, ENERGY, 3, 1), O(0x0B, POWER, 3, 1), O(0x0C, VOLTAGE, 2, 1),
    O(0x0D, PM25, 2, 1), O(0x0E, PM10, 2, 1), O(0x0F, GENERIC, 1, 1), O(0x10, POWER_ON, 1, 1),
    O(0x11, OPENING, 1, 1), O(0x12, CO2, 2, 1), O(0x13, TVOC, 2, 1), O(0x14, MOISTURE, 2, 1),
    O(0x15, BATTERY_LOW, 1, 1), O(0x16, BATTERY_CHARGING, 1, 1), O(0x17, CARBON_MONOXIDE, 1, 1), O(0x18, COLD, 1, 1),
    O(0x19, CONNECTIVITY, 1, 1), O(0x1A, DOOR, 1, 1), O(0x1B, GARAGE_DOOR, 1, 1), O(0x1C, GAS_DETECTED, 1, 1),
    O(0x1D, HEAT, 1, 1), O(0x1E, LIGHT, 1, 1), O(0x1F, UNLOCKED, 1, 1), O(0x20, WATER_LEAK, 1, 1),
    O(0x21, MOTION, 1, 1), O(0x22, MOVING, 1, 1), O(0x23, OCCUPANCY, 1, 1), O(0x24, PLUG, 1, 1),
    O(0x25, PRESENCE, 1, 1), O(0x26, PROBLEM, 1, 1), O(0x27, RUNNING, 1, 1), O(0x28, SAFETY, 1, 1),
    O(0x29, SMOKE, 1, 1), O(0x2A, SOUND, 1, 1), O(0x2B, TAMPER, 1, 1), O(0x2C, VIBRATION, 1, 1),
    O(0x2D, WINDOW, 1, 1), O(0x2E, HUMIDITY, 1, 100), O(0x2F, MOISTURE, 1, 100),
    O(0x3A, BUTTON, 1, 1), O(0x3B, COMMAND, VAR, 1), O(0x3C, DIMMER, 2, 1), O(0x3D, COUNT, 2, 1),
    O(0x3E, COUNT, 4, 1), O(0x3F, ROTATION, 2 | S, 1), O(0x40, DISTANCE, 2, 1), O(0x41, DISTANCE, 2, 100),
    O(0x42, DURATION, 3, 1), O(0x43, CURRENT, 2, 1), O(0x44, SPEED, 2, 1), O(0x45, TEMPERATURE, 2 | S, 10),
    O(0x46, UV_INDEX, 1, 1), O(0x47, VOLUME, 2, 10), O(0x48, VOLUME, 2, -10), O(0x49, FLOW, 2, 1),
    O(0x4A, VOLTAGE, 2, 100), O(0x4B, GAS, 3, 1), O(0x4C, GAS, 4, 1), O(0x4D, ENERGY, 4, 1),
    O(0x4E, VOLUME, 4, -10), O(0x4F, WATER, 4, -10), O(0x50, TIMESTAMP, 4, 1), O(0x51, ACCELERATION, 2, 1),
    O(0x52, GYROSCOPE, 2, 1), O(0x53, TEXT, VAR, 1), O(0x54, RAW, VAR, 1), O(0x55, VOLUME_STORAGE, 4, -10),
    O(0x56, CONDUCTIVITY, 2, 1), O(0x57, TEMPERATURE, 1 | S, 100), O(0x58, TEMPERATURE, 1 | S, 35), O(0x59, COUNT, 1 | S, 1),
    O(0x5A, COUNT, 2 | S, 1), O(0x5B, COUNT, 4 | S, 1), O(0x5C, POWER, 4 | S, 1), O(0x5D, CURRENT, 2 | S, 1),
    O(0x5E, DIRECTION, 2, 1), O(0x5F, PRECIPITATION, 2, 1), O(0x60, CHANNEL, 1, 1), O(0x61, ROTATIONAL_SPEED, 2, 1),
    O(0x62, SPEED, 4 | S, -10000), O(0x63, ACCELERATION, 4 | S, -1000), O(0x64, LIGHT_LEVEL, 1, 1), O(0x65, SETTINGS_REVISION, 1, 1),
    O(0x66, FREQUENCY, 2, 1), O(0x67, PROGRESS, 1, 1),
#undef O
};

static uint8_t obj_prop(uint8_t id, uint8_t *len, int16_t *mul)
{
    *mul = 1;
    *len = id == 0xF0 ? 2 : id == 0xF1 ? 4 : 3;
    if (id == 0xF0) return BLE_P_DEVICE_TYPE;
    if (id == 0xF1 || id == 0xF2) return BLE_P_FIRMWARE;
    if (id >= sizeof(OBJ) / sizeof(OBJ[0])) return BLE_P_NONE;
    *len = OBJ[id].len;
    *mul = OBJ[id].mul;
    return OBJ[id].prop;
}

static int32_t event(uint8_t prop, const uint8_t *d, size_t n) // -1 = none
{
    const uint8_t c = d[0];
    const uint8_t steps = n > 1 ? d[1] : 0;
    switch (prop)
    {
    case BLE_P_BUTTON:
        if (!c) return -1;
        return c <= 6 ? BLE_EV_PRESS + c - 1 : c == 0x80 ? BLE_EV_HOLD : c == 0x81 ? BLE_EV_RELEASE : BLE_EV_OTHER;
    case BLE_P_DIMMER:
        if (!c) return -1;
        return c <= 2 ? BLE_EVENT(BLE_EV_LEFT + c - 1, steps) : BLE_EV_OTHER;
    default: // command
        return c <= 2 ? BLE_EV_OFF + c : c <= 4 ? BLE_EVENT(BLE_EV_STEP_UP + c - 3, steps) : BLE_EV_OTHER;
    }
}

static double real(const uint8_t *d, size_t n) // little endian like all our targets
{
    float f;
    double v;
    if (n == 2)
    {
        const uint16_t h = ble_u16(d);
        const int e = h >> 10 & 31, m = h & 1023;
        v = e == 31 ? NAN : e ? ldexp(1024 + m, e - 25) : ldexp(m, -24);
        return h & 0x8000 ? -v : v;
    }
    if (n == 4) { memcpy(&f, d, 4); return f; }
    if (n == 8) { memcpy(&v, d, 8); return v; }
    return NAN;
}

// One object. seen: how many of each property there were, also those without a value (button 0x00): button_2 stays button_2
static void put(ble_decoded_t *out, uint8_t *seen, uint8_t prop, uint8_t fmt, int16_t mul, const uint8_t *d, size_t n)
{
    const uint8_t kind = ble_prop(prop)->kind, inst = ++seen[prop];
    int64_t v = 0;
    if (!n) return;
    if (kind == BLE_K_EVENT)
    {
        v = event(prop, d, n);
        if (v < 0) return;
    }
    else if (kind == BLE_K_TEXT)
    {
        char hex[BLE_TEXT_BYTES];
        if (prop == BLE_P_RAW)
        {
            if (n > (sizeof(hex) - 1) / 2) n = (sizeof(hex) - 1) / 2;
            for (size_t i = 0; i < n; i++)
            {
                hex[2 * i] = "0123456789abcdef"[d[i] >> 4];
                hex[2 * i + 1] = "0123456789abcdef"[d[i] & 15];
            }
            d = (const uint8_t *)hex;
            n *= 2;
        }
        if (ble_put_text(out, prop, (const char *)d, n)) out->v[out->n - 1].inst = inst;
        return;
    }
    else if (fmt == F_FLOAT)
    {
        const double f = real(d, n) * (mul == LB ? 0.45359237 : mul > 0 ? mul : -1.0 / mul);
        if (!(fabs(f) < INT32_MAX)) return; // also NaN
        v = kind == BLE_K_BIN ? f != 0 : llround(f);
    }
    else if (n > 4) return;
    else
    {
        for (size_t i = n; i--;) v = v << 8 | d[i];
        if (fmt == F_INT && d[n - 1] & 0x80) v -= 1LL << (8 * n);
        const int64_t num = mul == LB ? 45359237 : mul > 0 ? mul : 1, den = mul == LB ? 100000000 : mul < 0 ? -mul : 1;
        v = kind == BLE_K_BIN ? v != 0 : (v * num + (v < 0 ? -den : den) / 2) / den;
        if (kind != BLE_K_VER && (v > INT32_MAX || v < INT32_MIN)) return;
    }
    if (ble_put(out, prop, (int32_t)v)) out->v[out->n - 1].inst = inst;
}

static void objects(const uint8_t *p, size_t n, bool v1, ble_decoded_t *out)
{
    uint8_t seen[BLE_P_COUNT_] = {0}, id, len, fmt = F_UINT;
    int16_t mul;
    for (size_t i = 0; i < n;)
    {
        size_t l = 1; // packet id
        if (v1) // format << 5 | length, object id, data; the length includes the id
        {
            l = p[i] & 31;
            fmt = p[i++] >> 5;
            if (!l) continue;
            if (l > n - i) return;
            id = p[i++];
            l--;
        }
        else id = p[i++];
        const uint8_t prop = id ? obj_prop(id, &len, &mul) : BLE_P_NONE;
        if (!v1)
        {
            if (id && !prop) return; // unknown: its length is unknown too
            if (id)
            {
                fmt = len & S ? F_INT : F_UINT;
                l = len & ~S;
            }
            if (l == VAR)
            {
                if (i >= n) return;
                l = id == 0x3B ? (p[i] & 31) + 1 : p[i]; // command: length of the arguments, without the command itself
                i++;
            }
            if (l > n - i) return;
        }
        if (prop) put(out, seen, prop, fmt, mul, p + i, l);
        else if (!id && l) out->counter = p[i];
        i += l;
    }
}

static bool bthome(uint8_t fmt, bool enc, const uint8_t *mac, const uint8_t *info, size_t info_len, const uint8_t *p, size_t n,
                   const ble_in_t *in, ble_decoded_t *out)
{
    const bool v1 = fmt == BLE_FMT_BTHOME1;
    uint8_t buf[64], nonce[13];
    out->fmt = fmt;
    out->n = 0; // the values of standard services in the same advertisement would be the same ones again
    out->text[0] = 0;
    if (!enc)
    {
        objects(p, n, v1, out);
        return true;
    }
    out->enc = in->key ? BLE_ENC_BAD : BLE_ENC_NEED;
    if (!in->key || n <= 8 || n - 8 > sizeof(buf)) return true;
    n -= 8; // counter, tag
    memcpy(nonce, mac, 6);
    memcpy(nonce + 6, info, info_len);
    memcpy(nonce + 6 + info_len, p + n, 4);
    if (!ble_ccm_decrypt(in->key, nonce, 10 + info_len, v1 ? (const uint8_t *)"\x11" : NULL, v1, p, n, p + n + 4, buf)) return true;
    out->enc = BLE_ENC_OK;
    objects(buf, n, v1, out);
    out->counter = ble_u32(p + n) & INT32_MAX; // rather than the packet id: it does not repeat after 256 packets
    return true;
}

bool ble_dec_bthome(const uint8_t *p, size_t n, const ble_in_t *in, ble_decoded_t *out)
{
    if (n < 1 || p[0] >> 5 != 2) return false; // bit 0 encrypted, bit 1 MAC follows (old), bits 5-7 version
    const uint8_t info[3] = {0xD2, 0xFC, p[0]};
    const bool enc = p[0] & 1;
    uint8_t mac[6];
    memcpy(mac, in->mac, 6);
    if (p[0] & 2)
    {
        if (n < 7) return false;
        for (int i = 0; i < 6; i++) mac[i] = p[6 - i];
        p += 6;
        n -= 6;
    }
    return bthome(BLE_FMT_BTHOME, enc, mac, info, 3, p + 1, n - 1, in, out);
}
bool ble_dec_bthome1(const uint8_t *p, size_t n, const ble_in_t *in, ble_decoded_t *out)
{
    return n && bthome(BLE_FMT_BTHOME1, false, NULL, NULL, 0, p, n, in, out);
}
bool ble_dec_bthome1_enc(const uint8_t *p, size_t n, const ble_in_t *in, ble_decoded_t *out)
{
    return n && bthome(BLE_FMT_BTHOME1, true, in->mac, (const uint8_t *)"\x1E\x18", 2, p, n, in, out);
}
