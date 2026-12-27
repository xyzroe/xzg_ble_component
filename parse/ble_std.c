// Values of standard GATT characteristics as service data, JSON of Espruino / Puck.js
#include <string.h>
#include "ble_parse.h"

static bool std(ble_decoded_t *out, uint8_t prop, bool valid, int32_t raw)
{
    if (!valid || (out->fmt != BLE_FMT_GENERIC && out->fmt != BLE_FMT_STD)) return false; // a real format has the value already
    out->fmt = BLE_FMT_STD;
    return ble_put(out, prop, raw);
}
bool ble_dec_std_temp(const uint8_t *p, size_t n, const ble_in_t *in, ble_decoded_t *out)
{
    return n == 2 && std(out, BLE_P_TEMPERATURE, ble_u16(p) != 0x8000, (int16_t)ble_u16(p));
}
bool ble_dec_std_hum(const uint8_t *p, size_t n, const ble_in_t *in, ble_decoded_t *out)
{
    return n == 2 && std(out, BLE_P_HUMIDITY, ble_u16(p) <= 10000, ble_u16(p));
}
bool ble_dec_std_batt(const uint8_t *p, size_t n, const ble_in_t *in, ble_decoded_t *out)
{
    return n == 1 && std(out, BLE_P_BATTERY, p[0] <= 100, p[0]);
}

// {"t":21.5,"h":48,b:90}: short names, or the names of ble_props.h; quotes may be missing (E.toJS). Numbers, true and false only
static uint8_t js_prop(const char *k, size_t n)
{
    static const struct { char name[5]; uint8_t prop; } SHORT[] = {
        {"t", BLE_P_TEMPERATURE}, {"temp", BLE_P_TEMPERATURE}, {"h", BLE_P_HUMIDITY}, {"hum", BLE_P_HUMIDITY}, {"b", BLE_P_BATTERY},
        {"bat", BLE_P_BATTERY}, {"batt", BLE_P_BATTERY}, {"p", BLE_P_PRESSURE}, {"l", BLE_P_ILLUMINANCE}, {"lux", BLE_P_ILLUMINANCE}, {"v", BLE_P_VOLTAGE},
    };
    char s[24];
    if (n >= sizeof(s)) return BLE_P_NONE;
    memcpy(s, k, n);
    s[n] = 0;
    for (size_t i = 0; i < sizeof(SHORT) / sizeof(SHORT[0]); i++)
        if (!strcmp(SHORT[i].name, s)) return SHORT[i].prop;
    return ble_prop_find(s);
}

static bool js_num(const char *s, size_t n, int dec, int32_t *raw)
{
    size_t i = n && s[0] == '-';
    const size_t first = i;
    int64_t v = 0;
    int frac = -1; // digits behind the point
    bool up = false;
    if (n == 4 && !memcmp(s, "true", 4)) { *raw = 1; return true; }
    if (n == 5 && !memcmp(s, "false", 5)) { *raw = 0; return true; }
    for (; i < n; i++)
    {
        if (s[i] == '.' && frac < 0) { frac = 0; continue; }
        if (s[i] < '0' || s[i] > '9') return false;
        if (frac >= dec) { if (frac++ == dec) up = s[i] >= '5'; continue; }
        v = v * 10 + s[i] - '0';
        if (frac >= 0) frac++;
        if (v > INT32_MAX) return false;
    }
    if (n == first || (n == first + 1 && frac >= 0)) return false; // no digit
    for (frac = frac < 0 ? 0 : frac; frac < dec; frac++) v *= 10;
    v += up;
    if (v > INT32_MAX) return false;
    *raw = s[0] == '-' ? -v : v;
    return true;
}

bool ble_dec_espruino(const uint8_t *p, size_t n, const ble_in_t *in, ble_decoded_t *out)
{
    const char *s = (const char *)p, *const end = s + n;
    bool found = false;
    if (!n || *s++ != '{') return false;
    while (s < end)
    {
        const char *tok[2];
        size_t len[2];
        for (int k = 0; k < 2; k++) // name up to ':', value up to ',' or '}'
        {
            while (s < end && *s == ' ') s++;
            const char q = s < end && (*s == '"' || *s == '\'') ? *s++ : 0;
            tok[k] = s;
            while (s < end && (q ? *s != q : !strchr(k ? ",} " : ": ", *s))) s++;
            len[k] = s - tok[k];
            if (q && k) len[k] = 0; // a string is not a value
            if (q && s < end) s++;
            while (s < end && *s == ' ') s++;
            if (s >= end || (k ? *s != ',' && *s != '}' : *s != ':')) return found; // cut off, or nested
            s++;
        }
        const uint8_t prop = js_prop(tok[0], len[0]);
        const ble_prop_info_t *i = ble_prop(prop);
        const bool bin = i && i->kind == BLE_K_BIN, word = len[1] && (*tok[1] == 't' || *tok[1] == 'f');
        int32_t raw;
        // true is not a number, but 1 is true
        if (i && (bin || (i->kind == BLE_K_NUM && !word)) && js_num(tok[1], len[1], i->dec, &raw) && ble_put(out, prop, bin ? raw != 0 : raw))
        {
            out->fmt = BLE_FMT_ESPRUINO;
            found = true;
        }
        if (s[-1] == '}') break;
    }
    return found;
}
