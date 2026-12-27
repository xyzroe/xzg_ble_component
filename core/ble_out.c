#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "ble_int.h"

static void put(ble_out_t *o, const char *s, size_t n)
{
    if (o->fail) return;
    if (o->n + n + 1 > o->cap)
    {
        const size_t cap = (o->n + n + 1) * 3 / 2 + 64;
        char *p = realloc(o->p, cap);
        if (!p) { o->fail = true; return; }
        o->p = p;
        o->cap = cap;
    }
    memcpy(o->p + o->n, s, n);
    o->n += n;
    o->p[o->n] = 0;
}
void ble_out_raw(ble_out_t *o, const char *s) { put(o, s, strlen(s)); }
void ble_out_fmt(ble_out_t *o, const char *fmt, ...)
{
    char b[128];
    va_list a;
    va_start(a, fmt);
    vsnprintf(b, sizeof(b), fmt, a);
    va_end(a);
    ble_out_raw(o, b);
}
void ble_out_str(ble_out_t *o, const char *s)
{
    put(o, "\"", 1);
    for (; *s; s++)
    {
        if (*s == '"' || *s == '\\') put(o, "\\", 1);
        if ((unsigned char)*s < 0x20) ble_out_fmt(o, "\\u%04x", *s);
        else put(o, s, 1);
    }
    put(o, "\"", 1);
}

void ble_mac_str(char out[18], const uint8_t m[6])
{
    snprintf(out, 18, "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4], m[5]);
}

void ble_out_key(ble_out_t *o, uint8_t prop, uint8_t inst)
{
    const ble_prop_info_t *i = ble_prop(prop);
    if (inst > 1) ble_out_fmt(o, "\"%s_%u\"", i ? i->name : "", inst);
    else ble_out_fmt(o, "\"%s\"", i ? i->name : "");
}

void ble_out_value(ble_out_t *o, uint8_t prop, int32_t raw, const char *text)
{
    const ble_prop_info_t *i = ble_prop(prop);
    char b[32];
    if (!i) { ble_out_raw(o, "null"); return; }
    switch (i->kind)
    {
    case BLE_K_BIN: ble_out_raw(o, raw ? "true" : "false"); break;
    case BLE_K_EVENT: ble_out_str(o, ble_event_name(raw)); break;
    case BLE_K_TEXT: ble_out_str(o, text ? text : ""); break;
    case BLE_K_VER:
    {
        const uint32_t v = raw;
        if (v >> 24) ble_out_fmt(o, "\"%u.%u.%u.%u\"", (unsigned)(v >> 24), (unsigned)(v >> 16 & 255), (unsigned)(v >> 8 & 255), (unsigned)(v & 255));
        else ble_out_fmt(o, "\"%u.%u.%u\"", (unsigned)(v >> 16), (unsigned)(v >> 8 & 255), (unsigned)(v & 255));
        break;
    }
    case BLE_K_TIME:
    {
        const time_t t = raw;
        struct tm tm;
        gmtime_r(&t, &tm);
        strftime(b, sizeof(b), "\"%Y-%m-%dT%H:%M:%SZ\"", &tm);
        ble_out_raw(o, b);
        break;
    }
    default:
    {
        uint32_t u = raw < 0 ? 0u - (uint32_t)raw : (uint32_t)raw, div = 1;
        int dec = i->dec;
        for (; dec && u % 10 == 0; dec--) u /= 10; // no zeros at the end
        for (int k = 0; k < dec; k++) div *= 10;
        if (dec) ble_out_fmt(o, "%s%u.%0*u", raw < 0 ? "-" : "", (unsigned)(u / div), dec, (unsigned)(u % div));
        else ble_out_fmt(o, "%s%u", raw < 0 ? "-" : "", (unsigned)u);
    }
    }
}

void ble_out_state(ble_out_t *o, const ble_dev_t *d)
{
    ble_out_raw(o, "{\"rssi\":");
    if (d->seen) ble_out_fmt(o, "%d", d->rssi);
    else ble_out_raw(o, "null");
    for (int i = 0; i < d->n; i++)
    {
        const ble_slot_t *v = &d->v[i];
        ble_out_raw(o, ",");
        ble_out_key(o, v->prop, v->inst);
        ble_out_raw(o, ":");
        if (v->known) ble_out_value(o, v->prop, v->raw, d->text);
        else ble_out_raw(o, ble_prop(v->prop) && ble_prop(v->prop)->kind == BLE_K_EVENT ? "\"idle\"" : "null");
    }
    ble_out_raw(o, "}");
}

void ble_out_vals(ble_out_t *o, const ble_slot_t *v, int n, const char *text)
{
    static const char *const KIND[] = {"num", "bin", "event", "text", "time", "ver"};
    const char *sep = "";
    ble_out_raw(o, "[");
    for (int i = 0; i < n; i++)
    {
        const ble_prop_info_t *p = ble_prop(v[i].prop);
        if (!p) continue;
        ble_out_fmt(o, "%s{\"p\":\"%s\",\"i\":%u,\"k\":\"%s\",\"v\":", sep, p->name, v[i].inst, KIND[p->kind]);
        if (v[i].known) ble_out_value(o, v[i].prop, v[i].raw, text);
        else ble_out_raw(o, "null");
        if (p->unit) ble_out_fmt(o, ",\"u\":\"%s\"", p->unit);
        ble_out_raw(o, "}");
        sep = ",";
    }
    ble_out_raw(o, "]");
}

void ble_out_dev(ble_out_t *o, const ble_dev_t *d)
{
    static const char *const ENC[] = {"none", "need", "bad", "ok"};
    char mac[18];
    ble_mac_str(mac, d->mac);
    ble_out_fmt(o, "{\"mac\":\"%s\",\"id\":\"%s\",\"name\":", mac, d->id);
    ble_out_str(o, d->name);
    ble_out_fmt(o, ",\"fmt\":\"%s\",\"model\":", ble_fmt_name(d->fmt));
    ble_out_str(o, d->model);
    ble_out_fmt(o, ",\"enabled\":%s,\"online\":%s,\"enc\":\"%s\",\"key\":%s", d->enabled ? "true" : "false", d->online ? "true" : "false",
                ENC[d->enc & 3], d->has_key ? "true" : "false");
    if (d->seen) ble_out_fmt(o, ",\"rssi\":%d,\"age\":%u", d->rssi, (unsigned)((ble_now_ms() - d->seen_ms) / 1000));
    else ble_out_raw(o, ",\"rssi\":null,\"age\":null");
    if (d->body.height) ble_out_fmt(o, ",\"body\":{\"height\":%u,\"born\":%u,\"sex\":\"%s\"}", d->body.height, d->body.born, d->body.male ? "m" : "f");
    ble_out_raw(o, ",\"vals\":");
    ble_out_vals(o, d->v, d->n, d->text);
    ble_out_raw(o, "}");
}
