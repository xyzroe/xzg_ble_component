// Walks the AD structures of an advertisement and hands them to the decoders
#include <string.h>
#include <strings.h>
#include "ble_parse.h"

enum { SD, MFG }; // service data with a 16 bit UUID, manufacturer data
static const struct { uint8_t type; uint16_t id; ble_decoder_t fn; } DEC[] = {
    {SD, 0xFCD2, ble_dec_bthome}, {SD, 0x181C, ble_dec_bthome1}, {SD, 0x181E, ble_dec_bthome1_enc}, {SD, 0xFE95, ble_dec_mibeacon},
    {SD, 0x181A, ble_dec_atc}, {SD, 0x181D, ble_dec_scale}, {SD, 0x181B, ble_dec_scale2}, {SD, 0xFEAA, ble_dec_eddystone},
    {SD, 0x2A6E, ble_dec_std_temp}, {SD, 0x2A6F, ble_dec_std_hum}, {SD, 0x180F, ble_dec_std_batt}, {SD, 0x2A19, ble_dec_std_batt},
    {MFG, 0x004C, ble_dec_ibeacon}, {MFG, 0x0590, ble_dec_espruino},
};

static const char *const FMT[] = {
#define X(id, name) name,
    BLE_FMTS(X)
#undef X
};
const char *ble_fmt_name(uint8_t f) { return FMT[f < BLE_FMT_COUNT_ ? f : BLE_FMT_GENERIC]; }
uint8_t ble_fmt_find(const char *name)
{
    for (int i = 0; name && i < BLE_FMT_COUNT_; i++)
        if (!strcmp(FMT[i], name)) return i;
    return BLE_FMT_GENERIC;
}
bool ble_fmt_presence(uint8_t f) { return f == BLE_FMT_GENERIC || f == BLE_FMT_IBEACON || f == BLE_FMT_EDDYSTONE || f == BLE_FMT_ITAG; }

bool ble_put(ble_decoded_t *o, uint8_t prop, int32_t raw)
{
    uint8_t inst = 1;
    if (!prop || o->n >= BLE_VALUES_MAX) return false;
    for (int i = 0; i < o->n; i++) inst += o->v[i].prop == prop;
    o->v[o->n++] = (ble_val_t){.prop = prop, .inst = inst, .raw = raw};
    return true;
}

static bool utf8_ok(const char *s, size_t n) // no control characters either
{
    for (size_t i = 0; i < n;)
    {
        const uint8_t c = s[i++];
        int more = c < 0x80 ? 0 : (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : -1;
        if (more < 0 || c < 0x20 || c == 0x7F || c == 0xC0 || c == 0xC1) return false;
        for (; more; more--, i++)
            if (i >= n || (s[i] & 0xC0) != 0x80) return false;
    }
    return true;
}

bool ble_put_text(ble_decoded_t *o, uint8_t prop, const char *s, size_t n)
{
    if (o->text[0] || !n) return false;
    if (n >= sizeof(o->text)) // cut between characters
        for (n = sizeof(o->text) - 1; n && (s[n] & 0xC0) == 0x80; n--) {}
    if (!utf8_ok(s, n) || !ble_put(o, prop, 0)) return false;
    memcpy(o->text, s, n);
    o->text[n] = 0;
    return true;
}

bool ble_decode(const uint8_t *d, size_t len, const ble_in_t *in, ble_decoded_t *out)
{
    bool known = false, itag = false;
    memset(out, 0, sizeof(*out));
    out->counter = -1;
    for (size_t i = 0; i + 1 < len && d[i]; i += 1 + d[i])
    {
        const uint8_t type = d[i + 1], *p = d + i + 2;
        size_t n = d[i] - 1;
        if (i + 1 + d[i] > len) break; // cut off
        if (type == 0x08 || type == 0x09) // short / complete name
        {
            if (n >= sizeof(out->name))
                for (n = sizeof(out->name) - 1; n && (p[n] & 0xC0) == 0x80; n--) {}
            if (!utf8_ok((const char *)p, n)) continue;
            memcpy(out->name, p, n);
            out->name[n] = 0;
            itag = n >= 4 && !strncasecmp(out->name, "itag", 4);
        }
        else if ((type == 0x16 || type == 0xFF) && n >= 2)
        {
            for (size_t k = 0; k < sizeof(DEC) / sizeof(DEC[0]); k++)
                if (DEC[k].type == (type == 0xFF ? MFG : SD) && DEC[k].id == ble_u16(p)) known |= DEC[k].fn(p + 2, n - 2, in, out);
        }
    }
    if (!known && itag)
    {
        out->fmt = BLE_FMT_ITAG;
        out->model = "iTAG";
        known = true;
    }
    return known;
}
