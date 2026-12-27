// Home Assistant: one device config with a component for each value. Everything comes from the table in ble_props.h
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "ble_disc.h"

static const char *const STATE[] = {NULL, "measurement", "total", "total_increasing"};

static void opt(ble_out_t *o, const char *key, const char *val) // ,"key":"val"
{
    if (!val || !val[0]) return;
    ble_out_fmt(o, ",\"%s\":", key);
    ble_out_str(o, val);
}
static void title(char *b, size_t n, const ble_prop_info_t *p, uint8_t inst) // "uv_index", 2 -> "UV index 2"
{
    static const struct { const char *from, *to; } W[] = {{"co2", "CO2"}, {"pm25", "PM2.5"}, {"pm10", "PM10"}, {"tvoc", "TVOC"},
                                                         {"uv_index", "UV index"}, {"url", "URL"}, {"uuid", "UUID"}, {"rssi", "RSSI"}};
    const char *s = p->name;
    for (size_t i = 0; i < sizeof(W) / sizeof(W[0]); i++)
        if (!strcmp(W[i].from, s)) s = W[i].to;
    if (inst > 1) snprintf(b, n, "%s %u", s, inst);
    else snprintf(b, n, "%s", s);
    b[0] = toupper((unsigned char)b[0]);
    for (; *b; b++)
        if (*b == '_') *b = ' ';
}

static void comp(ble_out_t *o, const ble_dev_t *d, const ble_disc_ctx_t *c, uint8_t prop, uint8_t inst)
{
    const ble_prop_info_t *p = ble_prop(prop);
    char key[32], b[160];
    snprintf(key, sizeof(key), inst > 1 ? "%s_%u" : "%s", p->name, inst);
    ble_out_fmt(o, "\"%s\":{\"p\":\"%s\"", key, p->kind == BLE_K_BIN ? "binary_sensor" : p->kind == BLE_K_EVENT ? "event" : "sensor");
    title(b, sizeof(b), p, inst);
    opt(o, "name", b);
    snprintf(b, sizeof(b), "%s-ble_%s-%s", c->id, d->id, key);
    opt(o, "uniq_id", b);
    if (p->kind == BLE_K_EVENT)
    {
        const uint32_t m = ble_event_mask(prop);
        const char *sep = "";
        snprintf(b, sizeof(b), "%s/ble/%s/event/%s", c->base, d->id, key);
        opt(o, "stat_t", b);
        ble_out_raw(o, ",\"evt_typ\":[");
        for (int i = 0; i < BLE_EV_COUNT_; i++)
        {
            if (!(m >> i & 1)) continue;
            ble_out_fmt(o, "%s\"%s\"", sep, ble_event_name(i));
            sep = ",";
        }
        ble_out_raw(o, "]");
    }
    else ble_out_fmt(o, ",\"val_tpl\":\"{{ value_json.%s }}\"", key);
    if (p->kind == BLE_K_BIN) ble_out_raw(o, ",\"pl_on\":\"True\",\"pl_off\":\"False\"");
    opt(o, "dev_cla", p->ha_class);
    opt(o, "unit_of_meas", p->unit);
    opt(o, "stat_cla", STATE[p->state]);
    if (p->kind == BLE_K_NUM && p->dec) ble_out_fmt(o, ",\"sug_dsp_prc\":%u", p->dec);
    if (p->flags & BLE_F_DIAG) ble_out_raw(o, ",\"ent_cat\":\"diagnostic\"");
    if (p->flags & BLE_F_OFF) ble_out_raw(o, ",\"en\":false");
    ble_out_raw(o, "}");
}

void ble_ha_dev(ble_out_t *o, const ble_dev_t *d, const ble_disc_ctx_t *c)
{
    char b[160], mac[18];
    ble_mac_str(mac, d->mac);
    snprintf(b, sizeof(b), "%s-ble_%s", c->id, d->id);
    ble_out_raw(o, "{\"dev\":{\"ids\":[");
    ble_out_str(o, b);
    ble_out_fmt(o, "],\"cns\":[[\"bluetooth\",\"%s\"]]", mac);
    opt(o, "name", d->name);
    opt(o, "mdl", d->model);
    opt(o, "via_device", c->id);
    ble_out_raw(o, "},\"o\":{\"name\":\"xzg_ble_component\"}");
    snprintf(b, sizeof(b), "%s/ble/%s/state", c->base, d->id);
    opt(o, "stat_t", b);
    snprintf(b, sizeof(b), "%s/status", c->base);
    ble_out_raw(o, ",\"avty\":[{\"t\":");
    ble_out_str(o, b);
    snprintf(b, sizeof(b), "%s/ble/%s/avail", c->base, d->id);
    ble_out_raw(o, "},{\"t\":");
    ble_out_str(o, b);
    ble_out_raw(o, "}],\"avty_mode\":\"all\",\"cmps\":{");
    for (int i = 0; i < d->n; i++)
    {
        if (!ble_prop(d->v[i].prop)) continue;
        comp(o, d, c, d->v[i].prop, d->v[i].inst);
        ble_out_raw(o, ",");
    }
    comp(o, d, c, BLE_P_RSSI, 1);
    ble_out_raw(o, "}}");
}
