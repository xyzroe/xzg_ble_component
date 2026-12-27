// Topics <base>/ble/<id>/...
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ble_disc.h"

#define RETRY_MS 1000
#define BURST 8       // messages per tick, so that a reconnect with many devices does not block the worker
#define AVAIL_SET 128 // in ble_dev_t.due: the core has decided about the availability, a reconnect sends it again

static const ble_mqtt_io_t *s_io;
static atomic_bool s_connect, s_birth; // from the MQTT event handler
static bool s_up;                      // connected at least once; later a failed publish just waits
static bool s_retry;
static uint32_t s_retry_ms;
static int s_next;                     // device to start with, so that all get their turn

void ble_mqtt_set_io(const ble_mqtt_io_t *io) { s_io = io; }
const ble_mqtt_io_t *ble_mqtt_io(void) { return s_io; }
void ble_mqtt_on_connect(void) { s_connect = true; }
void ble_mqtt_on_ha_birth(void) { s_birth = true; }

static bool send(const ble_dev_t *d, const char *leaf, const char *data, int qos, bool retain)
{
    char t[128];
    const char *b = s_io && s_io->base ? s_io->base() : NULL;
    if (!s_io || !s_io->pub) return false;
    snprintf(t, sizeof(t), "%s/ble/%s/%s", b ? b : "XZG", d->id, leaf);
    return s_io->pub(t, data, (int)strlen(data), qos, retain) >= 0;
}
static bool pub(const ble_dev_t *d, const char *leaf, const char *data, int qos, bool retain) { return s_up && send(d, leaf, data, qos, retain); }
static bool failed(void)
{
    s_retry = true;
    s_retry_ms = ble_now_ms();
    return false;
}

static bool has_state(const ble_dev_t *d) // else it would replace the retained state by "nothing known" after a restart
{
    if (d->seen) return true;
    for (int i = 0; i < d->n; i++)
        if (d->v[i].known) return true;
    return false;
}
static bool send_avail(ble_dev_t *d)
{
    if (!pub(d, "avail", d->enabled && (d->online || ble_fmt_presence(d->fmt)) ? "online" : "offline", 0, true)) return failed();
    d->due &= ~BLE_DUE_AVAIL;
    return true;
}
static bool send_state(ble_dev_t *d)
{
    ble_out_t o = {0};
    bool event = false;
    for (int i = 0; i < d->n; i++)
    {
        const ble_prop_info_t *p = ble_prop(d->v[i].prop);
        event |= p && p->kind == BLE_K_EVENT && d->v[i].known;
    }
    ble_out_state(&o, d);
    const bool ok = !o.fail && pub(d, "state", o.p, 0, !event);
    free(o.p);
    if (!ok) return failed();
    d->due &= ~(BLE_DUE_STATE | BLE_DUE_NOW);
    d->pub_ms = ble_now_ms() | 1; // 0 = never
    return true;
}

void ble_mqtt_due(ble_dev_t *d, uint8_t what)
{
    if (what & BLE_DUE_CONFIG)
    {
        d->ha = d->homed = 2;                                  // see ble_disc.c
        if (!d->enabled || d->seen) what |= BLE_DUE_AVAIL;     // switched off or on again
        if (has_state(d)) what |= BLE_DUE_STATE;
    }
    if ((what & BLE_DUE_STATE) && !(d->due & AVAIL_SET) && ble_fmt_presence(d->fmt)) what |= BLE_DUE_AVAIL; // "online" never changes
    if (what & BLE_DUE_AVAIL) what |= AVAIL_SET;
    d->due |= what & ~BLE_DUE_CONFIG;
}

void ble_mqtt_event(const ble_dev_t *d, const ble_slot_t *v)
{
    ble_out_t o = {0};
    char leaf[40];
    const ble_prop_info_t *p = ble_prop(v->prop);
    const int steps = (int8_t)(v->raw >> 8);
    if (!s_up || !p || !d->enabled) return;
    snprintf(leaf, sizeof(leaf), v->inst > 1 ? "event/%s_%u" : "event/%s", p->name, v->inst);
    ble_out_fmt(&o, "{\"event_type\":\"%s\"", ble_event_name(v->raw));
    if (steps) ble_out_fmt(&o, ",\"steps\":%d", steps);
    ble_out_raw(&o, "}");
    if (!o.fail) pub(d, leaf, o.p, 0, false);
    free(o.p);
}

bool ble_mqtt_dev_offline(const ble_dev_t *d) { return send(d, "avail", "offline", 0, true); }

bool ble_mqtt_gone(ble_dev_t *d)
{
    if (!s_io) return true; // MQTT is not used by the host
    if (!s_up || s_retry) return false;
    return (ble_disc_gone(d) && pub(d, "state", "", 1, true) && pub(d, "avail", "", 1, true)) || failed();
}

void ble_mqtt_tick(void)
{
    ble_dev_t *d;
    const uint32_t now = ble_now_ms();
    if (!s_io) return;
    if (atomic_exchange(&s_connect, false))
    {
        s_up = true;
        s_retry = false;
        for (int i = 0; (d = ble_dev_at(i)); i++)
        {
            if (!d->enabled || d->seen || (d->due & AVAIL_SET)) d->due |= BLE_DUE_AVAIL;
            if (has_state(d)) d->due |= BLE_DUE_STATE | BLE_DUE_NOW;
        }
        ble_disc_connected();
    }
    if (atomic_exchange(&s_birth, false)) ble_disc_birth();
    if (!s_up) return;
    ble_disc_tick();
    if (s_retry && now - s_retry_ms < RETRY_MS) return;
    s_retry = false;
    int n = 0, left = BURST;
    while (ble_dev_at(n)) n++;
    for (int k = 0; k < n && left > 0; k++)
    {
        const int i = (s_next + k) % n;
        d = ble_dev_at(i);
        if (d->gone) continue;
        if (!d->enabled) d->due &= ~(BLE_DUE_STATE | BLE_DUE_NOW);
        // the state first: a device that comes back shows its new values at once
        if ((d->due & BLE_DUE_NOW) || ((d->due & BLE_DUE_STATE) && (!d->pub_ms || now - d->pub_ms >= ble_cfg()->pub_s * 1000u)))
        {
            if (!send_state(d)) return;
            left--;
        }
        if (d->due & BLE_DUE_AVAIL)
        {
            if (!send_avail(d)) return;
            left--;
        }
        if (left <= 0) s_next = i + 1;
    }
}

#ifdef BLE_HOST_TEST
void ble_mqtt_reset(void)
{
    s_connect = s_birth = s_up = s_retry = false;
    s_next = 0;
}
#endif
