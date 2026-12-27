// Discovery queue: at most one config per 200 ms. Switches and prefixes are read live; what was announced under an old
// prefix or before a switch was turned off is cleared first. BLE_DISC_* bits on flash remember it over a restart.
// ble_dev_t.ha / .homed: 1 = send or clear the config, 2 = changed just now (set by ble_mqtt_due), waits for the next values
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ble_disc.h"

#define RATE_MS 200
#define RETRY_MS 1000
#define REST_MS 3000 // a new device sends its values in several advertisements

typedef struct { char prefix[32]; bool on; } sys_t; // prefix in use; on = what the queue works towards
static sys_t s_sys[2];                              // Home Assistant, HOMEd
static const uint8_t BIT[2] = {BLE_DISC_HA, BLE_DISC_HOMED};
static bool s_started;                              // connected at least once
static uint32_t s_last_ms, s_wait, s_rest_ms;
static bool s_rest;

static uint8_t *due(ble_dev_t *d, int k) { return k ? &d->homed : &d->ha; }
static const char *prefix(int k)
{
    const ble_mqtt_io_t *io = ble_mqtt_io();
    const char *(*fn)(void) = k ? io->homed_prefix : io->ha_prefix;
    const char *p = fn ? fn() : NULL;
    return p && p[0] ? p : k ? "homed" : "homeassistant";
}
static bool wanted(int k)
{
    const ble_mqtt_io_t *io = ble_mqtt_io();
    bool (*fn)(void) = k ? io->homed_enabled : io->ha_enabled;
    return fn && fn();
}
static void all(int k)
{
    ble_dev_t *d;
    for (int i = 0; (d = ble_dev_at(i)); i++) *due(d, k) = 1;
}
static bool left(int k) // also a deleted device: ble_disc_gone() needs the prefix and the bit
{
    ble_dev_t *d;
    for (int i = 0; (d = ble_dev_at(i)); i++)
        if (d->gone || *due(d, k)) return true;
    return false;
}
static void use(int k)
{
    snprintf(s_sys[k].prefix, sizeof(s_sys[k].prefix), "%s", prefix(k));
    s_sys[k].on = true;
}

void ble_disc_connected(void)
{
    for (int k = 0; k < 2; k++)
    {
        if (!s_started)
        {
            use(k);
            s_sys[k].on = wanted(k);
        }
        if (s_sys[k].on || (ble_store_disc() & BIT[k])) all(k);
    }
    s_started = true;
    s_wait = 0;
}
void ble_disc_birth(void)
{
    if (s_started && s_sys[0].on) all(0);
}

// The goal (switch, prefix) changed: finish clearing under the old one, then start again under the new one
static void follow(int k)
{
    sys_t *s = &s_sys[k];
    const bool want = wanted(k), same = !strncmp(prefix(k), s->prefix, sizeof(s->prefix) - 1);
    if (s->on && (!want || !same))
    {
        s->on = false;
        all(k);
    }
    else if (!s->on && want && (same || !left(k)))
    {
        use(k);
        all(k);
    }
    if (!s->on && (ble_store_disc() & BIT[k]) && !left(k)) ble_store_set_disc(ble_store_disc() & ~BIT[k]);
}

static bool send(int k, const ble_dev_t *d, bool on) // on = false: clear
{
    const ble_mqtt_io_t *io = ble_mqtt_io();
    const char *id = io->device_id ? io->device_id() : NULL, *base = io->base ? io->base() : NULL;
    const ble_disc_ctx_t c = {.base = base ? base : "XZG", .id = id ? id : "xzg"};
    char topic[160], low[48];
    ble_out_t o = {0};
    if (!io->pub) return false;
    if (k)
    {
        size_t i = 0;
        for (; c.id[i] && i < sizeof(low) - 1; i++) low[i] = tolower((unsigned char)c.id[i]);
        low[i] = 0;
        snprintf(topic, sizeof(topic), "%s/custom/ble_%s_%s", s_sys[k].prefix, low, d->id);
    }
    else snprintf(topic, sizeof(topic), "%s/device/%s-ble_%s/config", s_sys[k].prefix, c.id, d->id);
    if (on)
    {
        if (!(ble_store_disc() & BIT[k])) ble_store_set_disc(ble_store_disc() | BIT[k]); // before the first one goes out
        (k ? ble_homed_dev : ble_ha_dev)(&o, d, &c);
    }
    const bool ok = !o.fail && io->pub(topic, on ? o.p : "", on ? (int)o.n : 0, on ? 0 : 1, 1) >= 0;
    free(o.p);
    return ok;
}

bool ble_disc_gone(ble_dev_t *d)
{
    for (int k = 0; k < 2; k++)
        if (ble_store_disc() & BIT[k])
        {
            if (!s_started || !send(k, d, false)) return false;
        }
    return true;
}

void ble_disc_tick(void)
{
    const uint32_t now = ble_now_ms();
    ble_dev_t *d;
    if (!s_started) return;
    for (int k = 0; k < 2; k++)
    {
        follow(k);
        for (int i = 0; (d = ble_dev_at(i)); i++)
        {
            if (*due(d, k) != 2) continue;
            *due(d, k) = s_sys[k].on || (ble_store_disc() & BIT[k]);
            s_rest = true;
            s_rest_ms = now;
        }
    }
    if (s_rest && now - s_rest_ms < REST_MS) return;
    s_rest = false;
    if (now - s_last_ms < s_wait) return;
    for (int k = 0; k < 2; k++)
        for (int i = 0; (d = ble_dev_at(i)); i++)
        {
            if (d->gone || !*due(d, k)) continue;
            const bool ok = send(k, d, s_sys[k].on);
            if (ok) *due(d, k) = 0;
            // HOMEd does not read the retained state again when a known device gets a new value
            if (ok && k && s_sys[k].on && d->pub_ms) ble_mqtt_due(d, BLE_DUE_STATE | BLE_DUE_NOW);
            s_last_ms = now;
            s_wait = ok ? RATE_MS : RETRY_MS;
            return;
        }
}

#ifdef BLE_HOST_TEST
void ble_disc_reset(void)
{
    memset(s_sys, 0, sizeof(s_sys));
    s_started = s_rest = false;
    s_wait = 0;
}
#endif
