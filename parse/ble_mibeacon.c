// Xiaomi MiBeacon v2-v5. Facts (object ids, product ids, nonces) from custom-components/ble_monitor (MIT) and Bluetooth-Devices/xiaomi-ble (Apache-2.0)
#include <math.h>
#include <string.h>
#include "ble_parse.h"

#define MOTION_OFF_S 120 // the sensors report motion again at most once in this time

enum { XMMF01JQD = 0x04E1, MJYD02YL = 0x07F6, RTCGQ02LM = 0x0A8D, CGPR1 = 0x0A83, K9B_1 = 0x1568, K9B_2 = 0x1569, K9B_3 = 0x0DFD, K9BB = 0x1C10,
       XMWXKG01YL = 0x1949, XMWXKG01LM = 0x2387, KS2BB = 0x520B, ES3 = 0x50FB, XMOSB01XS = 0x4683 };

static const struct { uint16_t id; const char *name; } MODEL[] = {
    {0x005D, "HHCCPOT002"}, {0x015D, "HHCCPOT002"}, {0x0098, "HHCCJCY01"}, {0x01D8, "Stratos"}, {0x0153, "YEE-RC"}, {0x02DF, "JQJCY01YM"},
    {0x03B6, "YLKG08YL"}, {0x03BC, "GCLS002"}, {0x040A, "WX08ZM"}, {0x045B, "LYWSD02"}, {0x055B, "LYWSD03MMC"}, {0x0576, "CGD1"},
    {0x0347, "CGG1"}, {0x01AA, "LYWSDCGQ"}, {0x03DD, "MUE4094RT"}, {MJYD02YL, "MJYD02YLA"}, {0x0387, "MHOC401"}, {0x0391, "MMC-W505"},
    // not in the list of #252
    {0x0C3C, "CGC1"}, {0x066F, "CGDK2"}, {0x0B48, "CGG1"}, {0x5808, "CGG3"}, {0x4F59, "CGDK3"}, {0x03D6, "CGH1"}, {CGPR1, "CGPR1"},
    {0x0997, "JTYJGD03MI"}, {K9B_1, "K9B-1BTN"}, {K9B_2, "K9B-2BTN"}, {K9B_3, "K9B-3BTN"}, {K9BB, "K9BB-1BTN"}, {0x1889, "MS1BB"},
    {0x2AEB, "HS1BB"}, {0x3F0F, "RS1BB"}, {0x3F4C, "PS1BB"}, {0x16E4, "LYWSD02MMC"}, {0x2542, "LYWSD02MMC"}, {0x098B, "MCCGQ02HL"},
    {0x06D3, "MHO-C303"}, {0x2832, "MJWSD05MMC"}, {0x4C47, "MJWSD05MMC"}, {0x5BEA, "MJWSD06MMC"}, {0x55B5, "MJWSD06MMC"},
    {0x9AB9, "MJWSD07MMC"}, {0x00DB, "MMC-T201-1"}, {RTCGQ02LM, "RTCGQ02LM"}, {0x0863, "SJWS01LM"}, {0x045C, "V-SK152"},
    {0x0083, "YM-K1501"}, {0x0113, "YM-K1501EU"}, {XMMF01JQD, "XMMF01JQD"}, {XMOSB01XS, "XMOSB01XS"}, {0x1203, "XMWSDJ04MMC"},
    {XMWXKG01YL, "XMWXKG01YL"}, {XMWXKG01LM, "XMWXKG01LM"}, {0x07BF, "YLAI003"}, {0x068E, "YLYK01YL-FANCL"}, {0x04E6, "YLYK01YL-VENFAN"},
    {0x03BF, "YLYB01YL-BHFRC"}, {0x20DB, "MJZNZ018H"}, {0x38BB, "PTX"}, {0x64C5, "PTX-F1"}, {0x3531, "XMPIRO2SXS"}, {0x3A61, "KS1"},
    {0x3E17, "KS1BP"}, {KS2BB, "KS2BB"}, {0x45C9, "MJTZC02YM"}, {0x4C04, "MJTZC02YM"}, {0x4D36, "MJTZC02YM"}, {0x4DCB, "MJTZC02YM"}, {ES3, "ES3"},
    {0x3BD5, "MJTZC01YM"}, {0x4FC2, "MJTZC01YM"}, {0x4B05, "MJTZC03YM"}, {0x8C98, "MJTZC05YM"}, {0x5968, "XMWS01XS"},
};

// Objects. Numbers: raw = value * a; of BLE_P_MOTION: seconds or minutes without motion, up to a = motion.
// BOOL: not 0. MAP: bits of a = values for "on", of b for "off". EVENT: value a = event b. SET: always 1
enum { U8, U16, S16, U24, U32, F32, BOOL, MAP, EVENT, SET };
static const uint8_t SIZE[] = {1, 2, 2, 3, 4, 4, 1, 1, 1, 0};
static const struct { uint16_t id; uint8_t off, type, prop, a, b; } OBJ[] = {
    {0x0003, 0, BOOL, BLE_P_MOTION, 0, 0}, {0x0007, 0, MAP, BLE_P_DOOR, 0x15, 0x2A}, {0x000A, 0, S16, BLE_P_TEMPERATURE, 1, 0}, {0x000F, 0, SET, BLE_P_MOTION, 0, 0},
    {0x1004, 0, S16, BLE_P_TEMPERATURE, 10, 0}, {0x1005, 0, BOOL, BLE_P_POWER_ON, 0, 0}, {0x1005, 1, U8, BLE_P_TEMPERATURE, 100, 0},
    {0x1006, 0, U16, BLE_P_HUMIDITY, 10, 0}, {0x1007, 0, U24, BLE_P_ILLUMINANCE, 100, 0}, {0x1008, 0, U8, BLE_P_MOISTURE, 100, 0},
    {0x1009, 0, U16, BLE_P_CONDUCTIVITY, 1, 0}, {0x100A, 0, U8, BLE_P_BATTERY, 1, 0}, {0x100D, 0, S16, BLE_P_TEMPERATURE, 10, 0},
    {0x100D, 2, U16, BLE_P_HUMIDITY, 10, 0}, {0x1010, 0, U16, BLE_P_FORMALDEHYDE, 1, 0}, {0x1012, 0, BOOL, BLE_P_POWER_ON, 0, 0},
    {0x1013, 0, U8, BLE_P_CONSUMABLE, 1, 0}, {0x1014, 0, BOOL, BLE_P_WATER_LEAK, 0, 0}, {0x1015, 0, BOOL, BLE_P_SMOKE, 0, 0}, {0x1017, 0, U32, BLE_P_MOTION, 0, 0},
    {0x1018, 0, BOOL, BLE_P_LIGHT, 0, 0}, {0x1019, 0, MAP, BLE_P_OPENING, 0x05, 0x02}, {0x101B, 0, U32, BLE_P_MOTION, 0, 0}, {0x2000, 4, U8, BLE_P_BATTERY, 1, 0},
    {0x4801, 0, F32, BLE_P_TEMPERATURE, 100, 0}, {0x4802, 0, U8, BLE_P_HUMIDITY, 100, 0}, {0x4803, 0, U8, BLE_P_BATTERY, 1, 0},
    {0x4804, 0, MAP, BLE_P_OPENING, 0x02, 0x04}, {0x4805, 0, F32, BLE_P_ILLUMINANCE, 100, 0}, {0x4806, 0, BOOL, BLE_P_WATER_LEAK, 0, 0},
    {0x4808, 0, F32, BLE_P_HUMIDITY, 100, 0}, {0x4810, 0, EVENT, BLE_P_BUTTON, 2, BLE_EV_DOUBLE}, {0x4818, 0, U16, BLE_P_MOTION, 30, 0},
    {0x483C, 0, BOOL, BLE_P_OCCUPANCY, 0, 0}, {0x484F, 0, U8, BLE_P_MOTION, 0, 0}, {0x4A01, 0, BOOL, BLE_P_BATTERY_LOW, 0, 0}, {0x4A08, 0, SET, BLE_P_MOTION, 0, 0},
    {0x4A08, 0, F32, BLE_P_ILLUMINANCE, 100, 0}, {0x4A0F, 0, MAP, BLE_P_OPENING, 0x02, 0}, {0x4A12, 0, MAP, BLE_P_OPENING, 0x02, 0x04},
    {0x4A13, 0, EVENT, BLE_P_BUTTON, 1, BLE_EV_PRESS}, {0x4A1A, 0, MAP, BLE_P_OPENING, 0x02, 0}, {0x4C01, 0, F32, BLE_P_TEMPERATURE, 100, 0},
    {0x4C02, 0, U8, BLE_P_HUMIDITY, 100, 0}, {0x4C03, 0, U8, BLE_P_BATTERY, 1, 0}, {0x4C08, 0, F32, BLE_P_HUMIDITY, 100, 0}, {0x4E01, 0, BOOL, BLE_P_BATTERY_LOW, 0, 0},
    {0x4E17, 0, MAP, BLE_P_OCCUPANCY, 0, 0x02}, {0x5003, 0, U8, BLE_P_BATTERY, 1, 0}, {0x5010, 0, EVENT, BLE_P_BUTTON, 2, BLE_EV_DOUBLE},
    {0x5403, 0, U8, BLE_P_BATTERY, 1, 0}, {0x5601, 0, BOOL, BLE_P_BATTERY_LOW, 0, 0}, {0x5A16, 0, MAP, BLE_P_OCCUPANCY, 0x02, 0x04},
    {0x5A16, 0, EVENT, BLE_P_BUTTON, 3, BLE_EV_DOUBLE}, {0x5C01, 0, F32, BLE_P_TEMPERATURE, 100, 0}, {0x5C02, 0, U8, BLE_P_HUMIDITY, 100, 0},
    {0x6012, 0, U8, BLE_P_HUMIDITY, 100, 0}, {0x601D, 0, U16, BLE_P_CO2, 1, 0}, {0x605D, 0, U8, BLE_P_TEMPERATURE, 100, 0},
};

static void buttons(ble_decoded_t *o, unsigned mask, uint8_t event) // bit 0 = button 1
{
    for (uint8_t i = 1; mask; i++, mask >>= 1)
        if ((mask & 1) && ble_put(o, BLE_P_BUTTON, event)) o->v[o->n - 1].inst = i;
}

static void obj_button(uint16_t dev, const uint8_t *p, ble_decoded_t *o) // 0x1001: button, value, kind of press
{
    static const uint8_t K9[] = {1, 2, 4, 3, 6, 5, 7}; // buttons pressed together
    static const uint8_t EV[] = {BLE_EV_PRESS, BLE_EV_DOUBLE, BLE_EV_LONG, 0, 0, BLE_EV_PRESS, BLE_EV_LONG};
    const uint8_t b = p[0], kind = p[2];
    if (dev == XMMF01JQD) // cube
    {
        if (b < 2) ble_put(o, BLE_P_DIMMER, b ? BLE_EV_LEFT : BLE_EV_RIGHT);
    }
    else if (dev == K9B_1 || dev == K9B_2 || dev == K9B_3)
    {
        const unsigned m = dev == K9B_1 ? b == 0 : dev == K9B_2 ? (b < 3 ? b + 1 : 0) : b < sizeof(K9) ? K9[b] : 0;
        if (kind < 3) buttons(o, m, kind == 0 ? BLE_EV_PRESS : kind == 1 ? BLE_EV_LONG : BLE_EV_DOUBLE);
    }
    else if (kind == 3) // dimmer
    {
        if (b < 2) ble_put(o, BLE_P_DIMMER, BLE_EVENT(b ? BLE_EV_LONG : BLE_EV_PRESS, p[1]));
    }
    else if (kind == 4) // turned; b != 0: turned while pressed
    {
        const uint8_t s = b ? b : p[1];
        ble_put(o, BLE_P_DIMMER, s < 128 ? BLE_EVENT(BLE_EV_RIGHT, s) : BLE_EVENT(BLE_EV_LEFT, 256 - s));
    }
    else if (kind < sizeof(EV) && b < 16) buttons(o, 1u << b, EV[kind]);
}

static void obj_click(uint16_t dev, uint8_t ev, const uint8_t *p, size_t n, ble_decoded_t *o) // xx0C, xx0D, xx0E: number of the button, or nothing
{
    const uint8_t b = n && dev != XMWXKG01LM && dev != KS2BB ? p[0] : 1;
    if (dev == K9BB)
    {
        if (b == 1 || b == 8 || b == 15) buttons(o, 1, b == 1 ? BLE_EV_PRESS : b == 8 ? BLE_EV_LONG : BLE_EV_DOUBLE);
    }
    else if (dev == XMWXKG01YL) buttons(o, b < 4 ? b : 0, ev); // 3 = both
    else if (b && b <= 16) buttons(o, 1u << (b - 1), ev);
}

// Thermometer MMC-T201-1, 0.01 degrees; formula of the app of the vendor, from xiaomi-ble
#define BODY_ERROR 0x7FF0
static int32_t body_temperature(int16_t skin, int16_t outer)
{
    const float t = skin / 100.0f;
    if (outer <= 0 || t < 31.327f) return skin;
    const float v = 110.975f - 4.86445f * t + 0.07764f * t * t + 0.454376f * fminf(t - outer / 100.0f, 1.5f);
    return lroundf(100 * fmaxf(v, t));
}

static void object(uint16_t dev, uint16_t id, const uint8_t *p, size_t n, ble_decoded_t *o)
{
    for (size_t i = 0; i < sizeof(OBJ) / sizeof(OBJ[0]); i++)
    {
        const uint8_t t = OBJ[i].type, a = OBJ[i].a, prop = OBJ[i].prop, *d = p + OBJ[i].off;
        if (OBJ[i].id != id || n < (size_t)OBJ[i].off + SIZE[t]) continue;
        int32_t v = 0;
        switch (t)
        {
        case U8: v = d[0]; break;
        case U16: v = ble_u16(d); break;
        case S16: v = (int16_t)ble_u16(d); break;
        case U24: v = ble_u24(d); break;
        case U32: v = ble_u32(d) > INT32_MAX ? INT32_MAX : (int32_t)ble_u32(d); break;
        case F32:
        {
            const uint32_t u = ble_u32(d);
            float f;
            memcpy(&f, &u, 4);
            if (!(fabsf(f) < 1e7f)) continue; // NaN too
            v = (int32_t)lroundf(f * a);
            break;
        }
        case BOOL: v = d[0] != 0; break;
        case SET: v = 1; break;
        case MAP:
            if (d[0] > 7 || !((a | OBJ[i].b) >> d[0] & 1)) continue;
            v = a >> d[0] & 1;
            break;
        case EVENT:
            if (d[0] != a) continue;
            v = OBJ[i].b;
        }
        if (id == 0x000A && !v) continue; // thermometer at rest
        if (t < F32) v = prop == BLE_P_MOTION ? v <= a : v * a;
        ble_put(o, prop, v);
    }
    const uint8_t low = id & 0xFF, high = id >> 8;
    if (id == 0x000F && n >= 3)
    {
        const uint32_t lx = ble_u24(p);
        if (dev == CGPR1) ble_put(o, BLE_P_ILLUMINANCE, lx * 100);
        else if (dev == MJYD02YL || dev == RTCGQ02LM) ble_put(o, BLE_P_LIGHT, lx >= 100);
    }
    else if (id == 0x1001 && n == 3) obj_button(dev, p, o);
    else if (id == 0x2000 && n >= 5) // skin, outside, battery
    {
        const int16_t skin = (int16_t)ble_u16(p), outer = (int16_t)ble_u16(p + 2);
        if (skin < BODY_ERROR) ble_put(o, BLE_P_TEMPERATURE, body_temperature(skin, outer < BODY_ERROR ? outer : 0));
    }
    else if (id == 0x484E && n)
    {
        if (dev == ES3 || dev == XMOSB01XS) ble_put(o, BLE_P_OCCUPANCY, p[0] != 0);
        else if (p[0]) ble_put(o, BLE_P_MOTION, 1);
    }
    else if (id == 0x4E16 && n == 9) // MJTZC02YM: profile, weight, time
    {
        const uint32_t w = ble_u32(p + 1);
        if (w && w < 100000) ble_put(o, BLE_P_WEIGHT, w);
    }
    else if (id == 0x4E16 && n && p[0] == 1) ble_put(o, BLE_P_OCCUPANCY, 1);
    else if (id == 0x6E16 && n >= 5) // body scales S400, 4 Pro: profile, weight 11 bits, heart rate 7, impedance 14
    {
        const uint32_t v = ble_u32(p + 1), w = v & 0x7FF;
        if (w && w != 0x7FF) // without weight: the impedance at 250 kHz, not used
        {
            ble_put(o, BLE_P_WEIGHT, w * 10);
            if (v >> 18) ble_put(o, BLE_P_IMPEDANCE, ((v >> 18) + 5) / 10);
        }
    }
    else if (low >= 0x0C && low <= 0x0E && (high == 0x4A || high == 0x4E || high == 0x56))
        obj_click(dev, low == 0x0C ? BLE_EV_PRESS : low == 0x0D ? BLE_EV_DOUBLE : BLE_EV_LONG, p, high == 0x4A ? 0 : n, o);
}

bool ble_dec_mibeacon(const uint8_t *p, size_t n, const ble_in_t *in, ble_decoded_t *o)
{
    if (n < 5) return false;
    const uint16_t ctl = ble_u16(p), dev = ble_u16(p + 2);
    const uint8_t ver = ctl >> 12;
    uint8_t text[32], mac[6]; // mac: lowest byte first, as in the packet
    size_t i = 5;
    if (ver < 2 || (ctl & 0x80)) return false; // 0x80: mesh
    for (int k = 0; k < 6; k++) mac[k] = in->mac[5 - k];
    if (ctl & 0x10)
    {
        if (n < i + 6 || memcmp(p + i, mac, 6)) return false; // another device, repeated by a gateway
        i += 6;
    }
    if (ctl & 0x20)
    {
        if (n <= i) return false;
        i += p[i] & 0x20 ? 2 : 1; // capabilities, I/O capabilities
    }
    o->fmt = BLE_FMT_MIBEACON;
    o->counter = p[4];
    for (size_t k = 0; k < sizeof(MODEL) / sizeof(MODEL[0]); k++)
        if (MODEL[k].id == dev) { o->model = MODEL[k].name; break; }
    if (!(ctl & 0x40) || n <= i) return true; // no object
    size_t len = n - i;
    const uint8_t *d = p + i;
    if (ctl & 0x08)
    {
        const bool old = ver < 4;
        const size_t tail = old ? 4 : 7; // counter 3, tag 4 (old: 1 byte that nobody can check)
        uint8_t nonce[13], key[BLE_KEY_BYTES];
        if (len <= tail || len - tail > sizeof(text)) return true;
        o->enc = BLE_ENC_NEED;
        len -= tail;
        const uint8_t *cnt = d + len;
        o->counter |= (int32_t)(ble_u24(cnt) & 0x7FFFFF) << 8;
        if (!in->key) return true;
        o->enc = BLE_ENC_BAD;
        if (old)
        {
            memcpy(nonce, p, 5);
            memcpy(nonce + 5, cnt, 3);
            memcpy(nonce + 8, mac, 5);
            memcpy(key, in->key, 6);
            memcpy(key + 6, "\x8d\x3d\x3c\x97", 4);
            memcpy(key + 10, in->key + 6, 6);
        }
        else
        {
            memcpy(nonce, mac, 6);
            memcpy(nonce + 6, p + 2, 3);
            memcpy(nonce + 9, cnt, 3);
            memcpy(key, in->key, sizeof(key));
        }
        if (!ble_ccm_decrypt(key, nonce, old ? 13 : 12, (const uint8_t *)"\x11", 1, d, len, old ? NULL : cnt + 3, text)) return true;
        d = text;
        if (old) // no tag: with a wrong key the lengths do not add up
        {
            size_t k = 0;
            while (k + 3 <= len) k += 3 + d[k + 2];
            if (k != len) return true;
        }
        o->enc = BLE_ENC_OK;
    }
    for (; len >= 3 && len >= 3u + d[2]; len -= 3 + d[2], d += 3 + d[2]) object(dev, ble_u16(d), d + 3, d[2], o);
    for (int k = 0; k < o->n; k++)
        if (o->v[k].prop == BLE_P_MOTION && o->v[k].raw) o->off_s = MOTION_OFF_S;
    return true;
}
