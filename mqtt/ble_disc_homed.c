// HOMEd: one retained device definition for homed-custom >= 2.2.0. Everything comes from the table in ble_props.h
#include <stdio.h>
#include "ble_disc.h"

static void part(ble_out_t *o, const ble_dev_t *d, const ble_disc_ctx_t *c, uint8_t prop, uint8_t inst, int what)
{
    static const char *const STATE[] = {NULL, "measurement", "total", "increasing"};
    const ble_prop_info_t *p = ble_prop(prop);
    char b[160];
    ble_out_fmt(o, inst > 1 ? "\"%s_%u\"" : "\"%s\"", p->homed, inst);
    if (what == 1)
    {
        ble_out_fmt(o, ":{\"type\":\"%s\"", p->kind == BLE_K_BIN ? "binary" : "sensor");
        if (p->ha_class && p->kind != BLE_K_EVENT) ble_out_fmt(o, ",\"class\":\"%s\"", p->ha_class);
        if (p->state) ble_out_fmt(o, ",\"state\":\"%s\"", STATE[p->state]);
        if (p->unit) ble_out_fmt(o, ",\"unit\":\"%s\"", p->unit);
        if (p->kind == BLE_K_NUM && p->dec) ble_out_fmt(o, ",\"round\":%u", p->dec);
        if (p->flags & BLE_F_DIAG) ble_out_raw(o, ",\"diagnostic\":true");
        ble_out_raw(o, "}");
    }
    else if (what == 2)
    {
        snprintf(b, sizeof(b), "%s/ble/%s/state", c->base, d->id);
        ble_out_raw(o, ":{\"inTopic\":");
        ble_out_str(o, b);
        ble_out_fmt(o, inst > 1 ? ",\"inPattern\":\"{{ json.%s_%u }}\"}" : ",\"inPattern\":\"{{ json.%s }}\"}", p->name, inst);
    }
}
static void list(ble_out_t *o, const ble_dev_t *d, const ble_disc_ctx_t *c, int what) // 0 = names, 1 = options, 2 = bindings
{
    for (int i = 0; i < d->n; i++)
    {
        if (!ble_prop(d->v[i].prop)) continue;
        part(o, d, c, d->v[i].prop, d->v[i].inst, what);
        ble_out_raw(o, ",");
    }
    part(o, d, c, BLE_P_RSSI, 1, what);
}

void ble_homed_dev(ble_out_t *o, const ble_dev_t *d, const ble_disc_ctx_t *c)
{
    char b[160];
    snprintf(b, sizeof(b), "%s (%s %s)", d->name, c->id, d->id); // HOMEd refuses a second device with the same name
    ble_out_raw(o, "{\"name\":");
    ble_out_str(o, b);
    snprintf(b, sizeof(b), "%s/ble/%s/avail", c->base, d->id);
    ble_out_raw(o, ",\"real\":true,\"availabilityTopic\":");
    ble_out_str(o, b);
    ble_out_raw(o, ",\"exposes\":[");
    list(o, d, c, 0);
    ble_out_raw(o, "],\"options\":{");
    list(o, d, c, 1);
    ble_out_raw(o, "},\"bindings\":{");
    list(o, d, c, 2);
    ble_out_raw(o, "}}");
}
