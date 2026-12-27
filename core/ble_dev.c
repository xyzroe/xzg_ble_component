// Added devices: values, repeats, timeouts. No IDF calls.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "ble_core.h"

#define REPEAT_MS 2000 // the same event without a packet number: silence that makes it a new one
#define WEB_MS 1000

typedef struct {
    ble_dev_t d;                    // first: ble_dev_t * is a dev_t *
    uint32_t ev_ms[BLE_VALUES_MAX]; // last packet with the event of this slot
    uint32_t born_ms, web_ms;
    bool late;                      // offline was decided without a single packet
    bool web;                       // something for the browser
} dev_t_;

static ble_dev_t **s_p; // list and values are changed under ble_lock()
static int s_n, s_cap;

ble_dev_t *ble_dev_at(int i) { return i >= 0 && i < s_n ? s_p[i] : NULL; }
static ble_dev_t *find(const uint8_t mac[6], bool gone)
{
    for (int i = 0; i < s_n; i++)
        if (s_p[i]->gone == gone && !memcmp(s_p[i]->mac, mac, 6)) return s_p[i];
    return NULL;
}
ble_dev_t *ble_dev_find(const uint8_t mac[6]) { return find(mac, false); }
int ble_dev_count(bool gone)
{
    int c = 0;
    for (int i = 0; i < s_n; i++) c += s_p[i]->gone == gone;
    return c;
}

ble_dev_t *ble_dev_alloc(const uint8_t mac[6])
{
    dev_t_ *x = calloc(1, sizeof(*x));
    if (!x) return NULL;
    memcpy(x->d.mac, mac, 6);
    snprintf(x->d.id, sizeof(x->d.id), "%02x%02x%02x%02x%02x%02x", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    x->d.enabled = true;
    ble_dev_restart(&x->d);
    return &x->d;
}
void ble_dev_restart(ble_dev_t *d)
{
    dev_t_ *x = (dev_t_ *)d;
    d->seen = d->online = false;
    d->counter = -1;
    x->born_ms = ble_now_ms();
    x->late = false;
}
void ble_dev_disabled(ble_dev_t *d)
{
    ble_lock();
    d->online = false;
    for (int i = 0; i < d->n; i++)
        if (ble_prop(d->v[i].prop)->kind == BLE_K_EVENT) d->v[i].known = false;
    ble_unlock();
    d->off_ms = d->event_ms = 0;
}

ble_dev_t *ble_dev_new(const uint8_t mac[6])
{
    ble_dev_t *d = ble_dev_alloc(mac);
    if (d && s_n == s_cap)
    {
        ble_dev_t **p = malloc((s_cap + 8) * sizeof(*p)), **old = s_p;
        if (!p) { free(d); return NULL; }
        if (s_n) memcpy(p, s_p, s_n * sizeof(*p));
        ble_lock();
        s_p = p;
        ble_unlock();
        s_cap += 8;
        free(old);
    }
    if (!d) return NULL;
    ble_lock();
    s_p[s_n++] = d;
    ble_unlock();
    return d;
}
void ble_dev_remove(ble_dev_t *d)
{
    for (int i = 0; i < s_n; i++)
        if (s_p[i] == d)
        {
            ble_lock();
            memmove(&s_p[i], &s_p[i + 1], (--s_n - i) * sizeof(*s_p));
            ble_unlock();
            free(d);
            return;
        }
}
void ble_dev_swap(ble_dev_t ***p, int *n)
{
    ble_dev_t **op = s_p;
    const int on = s_n;
    ble_lock();
    s_p = *p;
    s_n = *n;
    ble_unlock();
    s_cap = s_n;
    *p = op;
    *n = on;
}
void ble_dev_free_list(ble_dev_t **p, int n)
{
    for (int i = 0; i < n; i++) free(p[i]);
    free(p);
}

ble_slot_t *ble_slot(ble_slot_t *v, uint8_t *n, uint8_t prop, uint8_t inst, bool *added)
{
    for (int i = 0; i < *n; i++)
    {
        if (v[i].prop == prop && v[i].inst == inst) return &v[i];
        // There is one text per device. Eddystone sends UUID and URL in turn: the first kind stays, no other gets a slot
        if (ble_prop(prop) && ble_prop(prop)->kind == BLE_K_TEXT && ble_prop(v[i].prop)->kind == BLE_K_TEXT) return NULL;
    }
    if (!ble_prop(prop) || prop == BLE_P_RSSI || !inst || *n >= BLE_VALUES_MAX) return NULL;
    v[*n] = (ble_slot_t){.prop = prop, .inst = inst};
    if (added) *added = true;
    return &v[(*n)++];
}

void ble_dev_web(ble_dev_t *d) { ((dev_t_ *)d)->web = true; }

// Changed values (bit = slot) to the automations, MQTT and the browser
static void report(ble_dev_t *d, uint32_t chg)
{
    uint8_t due = 0;
    if (!chg) return;
    for (int i = 0; i < d->n; i++)
    {
        const ble_slot_t *v = &d->v[i];
        if (!(chg >> i & 1)) continue;
        const uint8_t kind = ble_prop(v->prop)->kind;
        const ble_change_t c = {.mac = d->mac, .id = d->id, .name = d->name, .prop = v->prop, .inst = v->inst, .raw = v->raw,
                                .text = kind == BLE_K_TEXT ? d->text : NULL};
        if (v->known && ble_cfg()->change) ble_cfg()->change(&c);
        if (kind == BLE_K_EVENT) ble_mqtt_event(d, v);
        due |= BLE_DUE_STATE | (kind == BLE_K_EVENT || kind == BLE_K_BIN ? BLE_DUE_NOW : 0);
    }
    ble_mqtt_due(d, due);
    ble_dev_web(d);
}
static uint32_t set(ble_dev_t *d, ble_slot_t *v, int32_t raw) // returns the bit of a changed slot
{
    if (v->known && v->raw == raw) return 0;
    ble_lock();
    v->raw = raw;
    v->known = true;
    ble_unlock();
    return 1u << (v - d->v);
}
static uint32_t set_all(ble_dev_t *d, uint8_t prop, int32_t raw)
{
    uint32_t chg = 0;
    for (int i = 0; i < d->n; i++)
        if (d->v[i].prop == prop) chg |= set(d, &d->v[i], raw);
    return chg;
}
static uint32_t later(uint32_t ms) // 0 = never
{
    const uint32_t t = ble_now_ms() + ms;
    return t ? t : 1;
}
static bool over(uint32_t t) { return t && (int32_t)(ble_now_ms() - t) >= 0; }

// A weighing without contact of the feet: the impedance and the body fat of the last one are not its own
static uint32_t scale_clear(ble_dev_t *d, const ble_decoded_t *r)
{
    uint32_t has = 0, chg = 0;
    for (int i = 0; i < r->n; i++) has |= r->v[i].prop == BLE_P_WEIGHT ? 1 : r->v[i].prop == BLE_P_IMPEDANCE ? 2 : r->v[i].prop == BLE_P_BODY_FAT ? 4 : 0;
    if (r->fmt != BLE_FMT_SCALE2 || !(has & 1)) return 0;
    ble_lock();
    for (int i = 0; i < d->n; i++)
    {
        ble_slot_t *v = &d->v[i];
        if (!v->known || !((v->prop == BLE_P_IMPEDANCE && !(has & 2)) || (v->prop == BLE_P_BODY_FAT && !(has & 4)))) continue;
        v->known = false;
        chg |= 1u << i;
    }
    ble_unlock();
    return chg;
}

static uint32_t values(ble_dev_t *d, const ble_decoded_t *r, bool *added)
{
    dev_t_ *x = (dev_t_ *)d;
    const uint32_t now = ble_now_ms();
    uint32_t chg = scale_clear(d, r);
    for (int i = 0; i < r->n; i++)
    {
        const int32_t raw = r->v[i].raw;
        ble_slot_t *v = ble_slot(d->v, &d->n, r->v[i].prop, r->v[i].inst, added);
        if (!v) continue;
        const int k = v - d->v;
        switch (ble_prop(v->prop)->kind)
        {
        case BLE_K_EVENT:
        {
            const bool again = r->counter < 0 && x->ev_ms[k] && v->raw == raw && now - x->ev_ms[k] < REPEAT_MS;
            x->ev_ms[k] = now ? now : 1;
            if (again) break;
            set(d, v, raw);
            chg |= 1u << k;
            d->event_ms = later(BLE_EVENT_MS);
            break;
        }
        case BLE_K_TEXT:
            if (v->known && !strcmp(d->text, r->text)) break;
            memcpy(d->text, r->text, sizeof(d->text));
            set(d, v, raw);
            chg |= 1u << k;
            break;
        default:
            chg |= set(d, v, raw);
            if (v->prop == BLE_P_MOTION) d->off_ms = raw && r->off_s ? later(r->off_s * 1000u) : 0;
        }
    }
    return chg;
}

void ble_dev_adv(const uint8_t mac[6], int8_t rssi, const uint8_t *data, size_t len)
{
    ble_dev_t *d = ble_dev_find(mac);
    ble_decoded_t r;
    ble_in_t in = {.rssi = rssi};
    if (d ? !d->enabled : !ble_nearby_on()) return;
    memcpy(in.mac, mac, 6);
    if (d)
    {
        const time_t t = time(NULL);
        struct tm tm;
        gmtime_r(&t, &tm);
        if (d->has_key) in.key = d->key;
        if (d->body.height) in.body = &d->body;
        if (tm.tm_year >= 124) in.year = tm.tm_year + 1900;
    }
    const bool known = ble_decode(data, len, &in, &r);
    if (!d) { ble_nearby_adv(mac, rssi, &r); return; }

    const bool first = !d->online;
    bool added = false;
    uint32_t chg = 0;
    ble_lock();
    d->rssi = rssi;
    d->seen_ms = ble_now_ms();
    d->seen = d->online = true;
    ble_unlock();
    if (known)
    {
        // A sensor that also sends a beacon stays a sensor. Stored only once: some devices change between two formats all the time
        if (r.fmt != d->fmt && (!ble_fmt_presence(r.fmt) || ble_fmt_presence(d->fmt)))
        {
            if (d->fmt == BLE_FMT_GENERIC) ble_store_dirty();
            if (!first && ble_fmt_presence(r.fmt) != ble_fmt_presence(d->fmt)) ble_mqtt_due(d, BLE_DUE_AVAIL);
            d->fmt = r.fmt;
            ble_dev_web(d);
        }
        if (r.model && !d->model[0])
        {
            snprintf(d->model, sizeof(d->model), "%s", r.model);
            added = true;
        }
        if (r.enc != d->enc && (r.enc != BLE_ENC_NONE || (r.n && !d->has_key))) // an encrypted device sends some packets open
        {
            d->enc = r.enc;
            ble_dev_web(d);
        }
        // Values and number of a packet count only when it could be read. With a key stored, open values of a
        // format that has encryption are somebody else's. Only the same number is a repeat, a lower one is a device with a new battery
        const bool forged = d->has_key && r.enc == BLE_ENC_NONE && (r.fmt == BLE_FMT_BTHOME || r.fmt == BLE_FMT_BTHOME1 || r.fmt == BLE_FMT_MIBEACON);
        if (r.n && !forged && r.enc != BLE_ENC_BAD && r.enc != BLE_ENC_NEED && (r.counter < 0 || r.counter != d->counter))
        {
            if (r.counter >= 0) d->counter = r.counter;
            chg = values(d, &r, &added);
        }
    }
    if (ble_fmt_presence(d->fmt)) ble_slot(d->v, &d->n, BLE_P_PRESENCE, 1, &added);
    if (ble_fmt_presence(d->fmt) || first) chg |= set_all(d, BLE_P_PRESENCE, 1);
    if (added)
    {
        ble_store_dirty();
        ble_mqtt_due(d, BLE_DUE_CONFIG);
        ble_dev_web(d);
    }
    if (first)
    {
        ble_mqtt_due(d, BLE_DUE_AVAIL | BLE_DUE_STATE | BLE_DUE_NOW);
        ble_dev_web(d);
    }
    report(d, chg);
}

static void offline(ble_dev_t *d)
{
    ((dev_t_ *)d)->late = true;
    ble_lock();
    d->online = false;
    ble_unlock();
    ble_mqtt_due(d, BLE_DUE_AVAIL);
    ble_dev_web(d);
    report(d, set_all(d, BLE_P_PRESENCE, 0));
}

static void timeouts(ble_dev_t *d)
{
    dev_t_ *x = (dev_t_ *)d;
    const uint32_t avail = (ble_cfg()->avail_min ? ble_cfg()->avail_min : 30) * 60000u;
    if (over(d->off_ms))
    {
        d->off_ms = 0;
        report(d, set_all(d, BLE_P_MOTION, 0));
    }
    if (over(d->event_ms))
    {
        d->event_ms = 0;
        ble_lock();
        for (int i = 0; i < d->n; i++)
            if (ble_prop(d->v[i].prop)->kind == BLE_K_EVENT) d->v[i].known = false;
        ble_unlock();
        ble_mqtt_due(d, BLE_DUE_STATE | BLE_DUE_NOW);
        ble_dev_web(d);
    }
    if (d->online ? ble_now_ms() - d->seen_ms >= avail : !d->seen && !x->late && ble_now_ms() - x->born_ms >= avail)
        offline(d);
}

void ble_dev_all_offline(void)
{
    for (int i = 0; i < s_n; i++)
        if (s_p[i]->enabled && !s_p[i]->gone) offline(s_p[i]);
}

void ble_dev_tick(void)
{
    ble_out_t o = {0};
    for (int i = 0; i < s_n; i++)
    {
        ble_dev_t *d = s_p[i];
        dev_t_ *x = (dev_t_ *)d;
        if (d->gone)
        {
            if (!ble_mqtt_gone(d)) continue;
            ble_dev_remove(d);
            ble_store_dirty();
            i--;
            continue;
        }
        if (d->enabled) timeouts(d);
        if (!x->web || (x->web_ms && ble_now_ms() - x->web_ms < WEB_MS)) continue;
        x->web = false;
        x->web_ms = later(0);
        if (!ble_cfg()->notify) continue;
        o.n = 0;
        ble_out_dev(&o, d);
        if (!o.fail) ble_cfg()->notify("ble_dev", o.p);
    }
    free(o.p);
    ble_mqtt_tick();
}

// ---- any task ----
bool xzg_ble_get(const uint8_t mac[6], uint8_t prop, uint8_t inst, int32_t *raw, uint32_t *age_s)
{
    bool ok = false;
    const uint32_t now = ble_now_ms();
    ble_lock();
    const ble_dev_t *d = ble_dev_find(mac);
    for (int i = 0; d && i < d->n; i++)
    {
        const ble_slot_t *v = &d->v[i];
        if (v->prop != prop || v->inst != inst || !v->known) continue;
        if (raw) *raw = v->raw;
        if (age_s) *age_s = (int32_t)(now - d->seen_ms) > 0 ? (now - d->seen_ms) / 1000 : 0;
        ok = true;
        break;
    }
    ble_unlock();
    return ok;
}
int xzg_ble_online(void)
{
    int c = 0;
    ble_lock();
    for (int i = 0; i < s_n; i++) c += s_p[i]->online && !s_p[i]->gone;
    ble_unlock();
    return c;
}
