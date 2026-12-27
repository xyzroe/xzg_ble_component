// Commands, devices nearby, status. Runs in the worker task. No IDF calls.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ble_core.h"
#include "esp_log.h"

static const char *TAG = "ble";
#define NEARBY 16
#define SEARCH_MS 120000
#define STATUS_MS 5000
#define RATE_MS 2000

// ---- nearby ----
typedef struct {
    uint8_t mac[6], fmt, enc, n;
    int8_t rssi;
    uint32_t ms;
    const char *model; // flash
    char name[32], text[BLE_TEXT_BYTES];
    ble_slot_t v[BLE_VALUES_MAX];
} near_t;
static near_t *s_near; // NEARBY entries, only while searching
static int s_nnear;
static uint32_t s_search_ms; // last request

bool ble_nearby_on(void) { return s_near != NULL; }
static int worth(uint8_t fmt, int8_t rssi) { return (fmt != BLE_FMT_GENERIC ? 256 : 0) + rssi; } // the lowest one makes room
static near_t *near_find(const uint8_t mac[6])
{
    for (int i = 0; i < s_nnear; i++)
        if (!memcmp(s_near[i].mac, mac, 6)) return &s_near[i];
    return NULL;
}

void ble_nearby_adv(const uint8_t mac[6], int8_t rssi, const ble_decoded_t *r)
{
    near_t *e = near_find(mac);
    if (!s_near || (!e && r->fmt == BLE_FMT_GENERIC && !r->name[0])) return;
    if (!e)
    {
        if (s_nnear < NEARBY) e = &s_near[s_nnear++];
        else
        {
            e = s_near;
            for (int i = 1; i < NEARBY; i++)
                if (worth(s_near[i].fmt, s_near[i].rssi) < worth(e->fmt, e->rssi)) e = &s_near[i];
            if (worth(r->fmt, rssi) <= worth(e->fmt, e->rssi)) return;
        }
        memset(e, 0, sizeof(*e));
        memcpy(e->mac, mac, 6);
    }
    e->rssi = rssi;
    e->ms = ble_now_ms();
    if (r->name[0]) memcpy(e->name, r->name, sizeof(e->name));
    if (r->fmt == BLE_FMT_GENERIC) return;
    if (!ble_fmt_presence(r->fmt) || ble_fmt_presence(e->fmt)) e->fmt = r->fmt;
    if (r->model) e->model = r->model;
    if (r->enc != BLE_ENC_NONE || r->n) e->enc = r->enc;
    for (int i = 0; i < r->n; i++)
    {
        ble_slot_t *v = ble_slot(e->v, &e->n, r->v[i].prop, r->v[i].inst, NULL);
        if (!v) continue;
        v->known = true;
        v->raw = r->v[i].raw;
        if (ble_prop(v->prop)->kind == BLE_K_TEXT) memcpy(e->text, r->text, sizeof(e->text));
    }
}

static const char *nearby(ble_out_t *o)
{
    static const char *const ENC[] = {"none", "need", "bad", "ok"};
    if (!s_near)
    {
        if (!(s_near = calloc(NEARBY, sizeof(*s_near)))) return "noMem";
        s_nnear = 0;
        ble_scan_search(true);
    }
    s_search_ms = ble_now_ms();
    ble_out_fmt(o, "{\"left\":%d,\"devices\":[", SEARCH_MS / 1000);
    const char *sep = "";
    for (int i = 0; i < s_nnear; i++)
    {
        const near_t *e = &s_near[i];
        char mac[18];
        if (ble_dev_find(e->mac)) continue;
        ble_mac_str(mac, e->mac);
        ble_out_fmt(o, "%s{\"mac\":\"%s\",\"name\":", sep, mac);
        ble_out_str(o, e->name);
        ble_out_fmt(o, ",\"fmt\":\"%s\",\"model\":", ble_fmt_name(e->fmt));
        ble_out_str(o, e->model ? e->model : "");
        ble_out_fmt(o, ",\"enc\":\"%s\",\"rssi\":%d,\"age\":%u,\"vals\":", ENC[e->enc & 3], e->rssi, (unsigned)((ble_now_ms() - e->ms) / 1000));
        ble_out_vals(o, e->v, e->n, e->text);
        ble_out_raw(o, "}");
        sep = ",";
    }
    ble_out_raw(o, "]}");
    return NULL;
}

// ---- status ----
uint32_t ble_adv_count;
static uint32_t s_rate, s_rate_ms, s_status_ms;
static char s_status[192]; // as sent last

static void status(ble_out_t *o)
{
    const char *err = ble_scan_err() ? ble_scan_err() : ble_store_failed() ? "noStorage" : NULL;
    const uint32_t past = ble_now_ms() - s_search_ms;
    ble_out_fmt(o, "{\"running\":%s,\"scanning\":%s,\"rate\":%u", ble_running() ? "true" : "false",
                ble_running() && !ble_scan_err() ? "true" : "false", (unsigned)s_rate);
    ble_out_fmt(o, ",\"devices\":%d,\"online\":%d,\"max\":%d,\"nearby\":%u,\"err\":", ble_dev_count(false), xzg_ble_online(), CONFIG_XZG_BLE_PARSE_MAX_DEV,
                (unsigned)(s_near && past < SEARCH_MS ? (SEARCH_MS - past) / 1000 : 0));
    if (err) ble_out_str(o, err);
    else ble_out_raw(o, "null");
    ble_out_raw(o, "}");
}

void ble_cmd_reset(void)
{
    free(s_near);
    s_near = NULL;
    s_nnear = 0;
    s_rate = ble_adv_count = 0;
    s_rate_ms = s_status_ms = ble_now_ms();
    s_status[0] = 0;
}

void ble_cmd_tick(void)
{
    const uint32_t now = ble_now_ms();
    if (s_near && now - s_search_ms >= SEARCH_MS)
    {
        free(s_near);
        s_near = NULL;
        s_nnear = 0;
        ble_scan_search(false);
    }
    for (int i = 0; i < s_nnear; i++)
        if (now - s_near[i].ms >= SEARCH_MS) s_near[i--] = s_near[--s_nnear]; // went away while the page stays open
    if (now - s_rate_ms >= RATE_MS)
    {
        s_rate = (uint64_t)ble_adv_count * 1000 / (now - s_rate_ms);
        ble_adv_count = 0;
        s_rate_ms = now;
    }
    if (now - s_status_ms < STATUS_MS || !ble_cfg()->notify) return;
    ble_out_t o = {0};
    s_status_ms = now;
    status(&o);
    if (!o.fail && strcmp(o.p, s_status))
    {
        snprintf(s_status, sizeof(s_status), "%s", o.p);
        ble_cfg()->notify("ble_status", o.p);
    }
    free(o.p);
}

// ---- commands ----
static const char *add(const cJSON *j, const uint8_t mac[6], ble_out_t *o)
{
    if (ble_dev_find(mac)) return "exists";
    if (ble_dev_count(false) >= CONFIG_XZG_BLE_PARSE_MAX_DEV) return "full";
    ble_dev_t *d = ble_dev_alloc(mac), *old = NULL; // checked before the table changes
    if (!d) return "noMem";
    const near_t *e = near_find(mac);
    if (e)
    {
        d->fmt = e->fmt;
        d->enc = e->enc;
        if (e->model) snprintf(d->model, sizeof(d->model), "%s", e->model);
    }
    const char *err = ble_json_fields(j, d);
    if (!d->name[0]) // trailing or only spaces in the advertisement: not a name
        snprintf(d->name, sizeof(d->name), "%s", e && strspn(e->name, " ") < strlen(e->name) ? e->name : d->model[0] ? d->model : d->id);
    const ble_dev_t want = *d;
    free(d);
    if (err) return err;
    // Deleted a moment ago and not cleared everywhere: goes on with the same entities
    for (int i = 0; !old && (d = ble_dev_at(i)); i++)
        if (d->gone && !memcmp(d->mac, mac, 6)) old = d;
    if (!old && !(d = ble_dev_new(mac))) return "noMem";
    if (old) d = old;
    const ble_dev_t was = *d;
    ble_lock();
    *d = want;
    if (old)
    {
        d->n = was.n;
        memcpy(d->v, was.v, sizeof(d->v));
        for (int i = 0; i < d->n; i++) d->v[i].known = false;
        d->ha = was.ha;
        d->homed = was.homed;
    }
    ble_unlock();
    ble_dev_restart(d);
    if ((err = ble_store_save()))
    {
        if (!old) ble_dev_remove(d);
        else { ble_lock(); *d = was; ble_unlock(); }
        return err;
    }
    ble_mqtt_due(d, BLE_DUE_CONFIG);
    ble_dev_web(d);
    ble_out_dev(o, d);
    return NULL;
}

static const char *change(const cJSON *j, ble_dev_t *d, ble_out_t *o)
{
    ble_dev_t w = *d;
    const char *err = ble_json_fields(j, &w);
    if (err) return err;
    const ble_dev_t was = *d;
    const bool key = w.has_key != d->has_key || memcmp(w.key, d->key, sizeof(w.key));
    const bool onoff = w.enabled != d->enabled, name = strcmp(w.name, d->name) != 0;
    if (key || onoff || name || w.body.height != d->body.height || w.body.born != d->body.born || w.body.male != d->body.male)
    {
        *d = w;
        if ((err = ble_store_save())) { *d = was; return err; }
        if (key)
        {
            d->counter = -1; // the packet that could not be read may come again
            if (!d->has_key && d->enc != BLE_ENC_NONE) d->enc = BLE_ENC_NEED;
        }
        if (onoff && d->enabled) ble_dev_restart(d);
        if (onoff && !d->enabled) ble_dev_disabled(d);
        if (onoff || name) ble_mqtt_due(d, BLE_DUE_CONFIG | (onoff && !d->enabled ? BLE_DUE_AVAIL : 0));
        ble_dev_web(d);
    }
    ble_out_dev(o, d);
    return NULL;
}

static const char *delete(ble_dev_t *d, ble_out_t *o)
{
    char mac[18], js[48];
    d->gone = true;
    const char *err = ble_store_save();
    if (err) { d->gone = false; return err; }
    memset(d->key, 0, sizeof(d->key));
    d->has_key = false;
    ble_mac_str(mac, d->mac);
    snprintf(js, sizeof(js), "{\"mac\":\"%s\",\"gone\":true}", mac);
    if (ble_cfg()->notify) ble_cfg()->notify("ble_dev", js);
    for (int i = 0; ble_dev_count(true) > CONFIG_XZG_BLE_PARSE_MAX_DEV && (d = ble_dev_at(i)); i++) // the broker is away for long: forget the oldest
        if (d->gone) { ble_dev_remove(d); break; }
    ble_out_raw(o, "{\"ok\":true}");
    return NULL;
}

static const char *run(const char *name, const char *json, int len, ble_out_t *o)
{
#define IS(x) (!strcmp(name, x))
    if (len > BLE_JSON_MAX) return "tooLong";
    if (IS("status")) { status(o); return NULL; }
    if (IS("nearby")) return nearby(o);
    if (IS("devices"))
    {
        const char *sep = "";
        const ble_dev_t *d;
        ble_out_raw(o, "{\"devices\":[");
        for (int i = 0; (d = ble_dev_at(i)); i++)
        {
            if (d->gone) continue;
            ble_out_raw(o, sep);
            ble_out_dev(o, d);
            sep = ",";
        }
        ble_out_raw(o, "]}");
        return NULL;
    }
    if (!IS("add") && !IS("set") && !IS("delete")) return "unknownCmd";
    uint8_t mac[6];
    const char *e, *end = NULL;
    cJSON *j = len > 0 ? cJSON_ParseWithLengthOpts(json, len, &end, false) : NULL;
    while (j && end < json + len && strchr(" \t\r\n", *end)) end++; // a final zero counts as space too
    if (!cJSON_IsObject(j) || end != json + len) e = "badJson";
    else if (!ble_json_mac(j, mac)) e = "badMac";
    else if (IS("add")) e = add(j, mac, o);
    else
    {
        ble_dev_t *d = ble_dev_find(mac);
        e = !d ? "notFound" : IS("set") ? change(j, d, o) : delete(d, o);
    }
    cJSON_Delete(j);
    return e;
#undef IS
}

void ble_cmd_run(const char *name, const char *json, int len, ble_reply_t *reply)
{
    ble_out_t o = {0};
    const char *e = run(name, json, len, &o);
    if (!e && o.fail) e = "noMem";
    if (e)
    {
        free(o.p);
        o = (ble_out_t){0};
        ble_out_raw(&o, "{\"event\":\"error\",\"cmd\":");
        ble_out_str(&o, name);
        ble_out_fmt(&o, ",\"reason\":\"%s\"}", e);
        ESP_LOGW(TAG, "%s: %s", name, e);
    }
    if (o.fail)
    {
        free(o.p);
        o.p = NULL;
    }
    *reply = (ble_reply_t){.json = o.p, .reason = o.p ? e : "noMem"};
}

// ---- any task ----
typedef struct { const char *name, *json; int len; ble_reply_t *reply; } call_t;
static void call(void *arg)
{
    const call_t *c = arg;
    ble_cmd_run(c->name, c->json, c->len, c->reply);
}
esp_err_t xzg_ble_command(const char *name, const char *json, int len, ble_reply_t *reply)
{
    if (!reply) return ESP_ERR_INVALID_ARG;
    *reply = (ble_reply_t){0};
    if (!name || len < 0) return ESP_ERR_INVALID_ARG;
    call_t c = {name, json, json ? len : 0, reply};
    return ble_run(call, &c);
}
void xzg_ble_reply_free(ble_reply_t *reply)
{
    free(reply->json);
    reply->json = NULL;
}
