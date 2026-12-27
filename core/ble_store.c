// devices.json: added devices with keys. Replaced atomically (.tmp, fsync, rename). Written and parsed device by device, so that
// a long list does not need a large block of memory. Plain POSIX, no IDF calls.
#include <errno.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "ble_core.h"
#include "ble_filter.h"
#include "ble_mqtt.h"
#include "esp_log.h"

static const char *TAG = "ble_store";
#define SAVE_MS 5000
#define RETRY_MS 60000
#define FILE_MAX (256 * 1024)

static char s_root[64];  // "" = nothing is stored
static uint8_t s_disc;
static bool s_dirty, s_failed;
static bool s_unread;    // the file is there but could not be read: do not write an empty list over it
static uint32_t s_save_ms;

// ---- one device ----
static int hexval(char c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; }
static bool name_ok(const char *s) // UTF-8 without control characters, not only spaces
{
    const size_t n = strlen(s);
    if (n >= BLE_NAME_BYTES || strspn(s, " ") == n) return false;
    for (size_t i = 0; i < n;)
    {
        const uint8_t c = s[i++];
        int more = c < 0x80 ? 0 : c >= 0xC2 && c < 0xE0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : c >= 0xF0 && c < 0xF5 ? 3 : -1;
        if (more < 0 || c < 0x20 || c == 0x7F) return false;
        for (; more; more--)
            if ((s[i++] & 0xC0) != 0x80) return false; // the final zero too
    }
    return true;
}
static bool whole(const cJSON *j, int min, int max) { return cJSON_IsNumber(j) && j->valuedouble == j->valueint && j->valueint >= min && j->valueint <= max; }

bool ble_json_mac(const cJSON *j, uint8_t mac[6])
{
    const uint64_t m = bf_parse_mac(cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(j, "mac")));
    if (m == BF_MAC_INVALID || !m || m == 0xFFFFFFFFFFFFull) return false;
    for (int i = 0; i < 6; i++) mac[i] = m >> (40 - 8 * i);
    return true;
}

const char *ble_json_fields(const cJSON *j, ble_dev_t *d)
{
    const cJSON *v;
    if ((v = cJSON_GetObjectItemCaseSensitive(j, "name")))
    {
        if (!cJSON_IsString(v) || !name_ok(v->valuestring)) return "badName";
        strcpy(d->name, v->valuestring);
    }
    if ((v = cJSON_GetObjectItemCaseSensitive(j, "enabled")))
    {
        if (!cJSON_IsBool(v)) return "badJson";
        d->enabled = cJSON_IsTrue(v);
    }
    if ((v = cJSON_GetObjectItemCaseSensitive(j, "key")))
    {
        const char *s = cJSON_GetStringValue(v);
        const size_t n = s ? strlen(s) : 1;
        if (n != 0 && n != 24 && n != 32) return "badKey";
        for (size_t i = 0; i < n; i++)
            if (hexval(s[i]) < 0) return "badKey";
        memset(d->key, 0, sizeof(d->key));
        for (size_t i = 0; i < n; i += 2) d->key[i / 2] = hexval(s[i]) << 4 | hexval(s[i + 1]);
        d->has_key = n != 0;
    }
    if ((v = cJSON_GetObjectItemCaseSensitive(j, "body")))
    {
        const cJSON *h = cJSON_GetObjectItemCaseSensitive(v, "height"), *b = cJSON_GetObjectItemCaseSensitive(v, "born");
        const char *s = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(v, "sex"));
        if (cJSON_IsNull(v)) d->body = (ble_body_t){0};
        else if (!whole(h, 100, 220) || !whole(b, 1900, 2100) || !s || (strcmp(s, "m") && strcmp(s, "f"))) return "badBody";
        else d->body = (ble_body_t){.height = h->valueint, .born = b->valueint, .male = s[0] == 'm'};
    }
    return NULL;
}

static ble_dev_t *dev_parse(const cJSON *j) // NULL = bad or no memory
{
    uint8_t mac[6];
    ble_dev_t *d = cJSON_IsObject(j) && ble_json_mac(j, mac) ? ble_dev_alloc(mac) : NULL;
    const cJSON *v;
    if (!d) return NULL;
    if (ble_json_fields(j, d) || !d->name[0]) { free(d); return NULL; }
    d->fmt = ble_fmt_find(cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(j, "fmt")));
    d->gone = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(j, "gone"));
    const char *m = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(j, "model"));
    if (m && strlen(m) < sizeof(d->model) && name_ok(m)) strcpy(d->model, m);
    cJSON_ArrayForEach(v, cJSON_GetObjectItemCaseSensitive(j, "vals"))
    {
        char s[40];
        int inst = 1;
        if (!cJSON_IsString(v) || strlen(v->valuestring) >= sizeof(s)) continue;
        strcpy(s, v->valuestring);
        char *u = strrchr(s, '_');
        if (!ble_prop_find(s) && u && (inst = atoi(u + 1)) > 1 && inst <= BLE_VALUES_MAX) *u = 0;
        ble_slot(d->v, &d->n, ble_prop_find(s), inst, NULL); // unknown (newer version): left out
    }
    return d;
}

static void dev_json(ble_out_t *o, const ble_dev_t *d)
{
    char mac[18];
    ble_mac_str(mac, d->mac);
    ble_out_fmt(o, "{\"mac\":\"%s\",\"name\":", mac);
    ble_out_str(o, d->name);
    ble_out_fmt(o, ",\"fmt\":\"%s\",\"model\":", ble_fmt_name(d->fmt));
    ble_out_str(o, d->model);
    ble_out_fmt(o, ",\"enabled\":%s", d->enabled ? "true" : "false");
    if (d->has_key && !d->gone)
    {
        ble_out_raw(o, ",\"key\":\"");
        for (int i = 0; i < BLE_KEY_BYTES; i++) ble_out_fmt(o, "%02x", d->key[i]);
        ble_out_raw(o, "\"");
    }
    if (d->body.height) ble_out_fmt(o, ",\"body\":{\"height\":%u,\"born\":%u,\"sex\":\"%s\"}", d->body.height, d->body.born, d->body.male ? "m" : "f");
    ble_out_raw(o, ",\"vals\":[");
    for (int i = 0; i < d->n; i++)
    {
        if (i) ble_out_raw(o, ",");
        ble_out_key(o, d->v[i].prop, d->v[i].inst);
    }
    ble_out_raw(o, d->gone ? "],\"gone\":true}" : "]}");
}

// ---- the whole text ----
static const char *ws(const char *p, const char *end)
{
    while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) p++;
    return p;
}
static cJSON *item(const char **p, const char *end)
{
    const char *e = NULL;
    cJSON *j = cJSON_ParseWithLengthOpts(*p, end - *p, &e, false);
    if (j) *p = ws(e, end);
    return j;
}
typedef struct { ble_dev_t **p; int n; uint8_t disc; bool v1; } list_t;

// strict: false = something is wrong with it; else what is damaged is left out
static bool parse(const char *p, list_t *l, bool strict)
{
    const char *const end = p + strlen(p);
#define EAT(c) (p < end && *p == (c) ? (p = ws(p + 1, end), true) : false)
    p = ws(p, end);
    if (!EAT('{')) return false;
    do
    {
        cJSON *k = item(&p, end);
        const char *name = cJSON_GetStringValue(k);
        const bool devs = name && !strcmp(name, "devices"), disc = name && !strcmp(name, "disc"), ver = name && !strcmp(name, "v");
        cJSON_Delete(k);
        if (!name || !EAT(':')) return false;
        if (!devs)
        {
            cJSON *v = item(&p, end);
            if (!v) return false;
            if (disc && cJSON_IsNumber(v)) l->disc = v->valueint & (BLE_DISC_HA | BLE_DISC_HOMED);
            if (ver) l->v1 = cJSON_IsNumber(v) && v->valueint == 1;
            cJSON_Delete(v);
            continue;
        }
        if (!EAT('[')) return false;
        if (EAT(']')) continue;
        do
        {
            cJSON *v = item(&p, end);
            if (!v) return false;
            ble_dev_t *d = dev_parse(v);
            cJSON_Delete(v);
            bool ok = d != NULL;
            for (int i = 0; ok && i < l->n; i++) ok = memcmp(l->p[i]->mac, d->mac, 6) != 0; // twice
            ble_dev_t **q = ok ? realloc(l->p, (l->n + 1) * sizeof(*q)) : NULL;
            if (q)
            {
                l->p = q;
                l->p[l->n++] = d;
                continue;
            }
            free(d);
            if (strict) return false;
            ESP_LOGW(TAG, "a device was left out");
        } while (EAT(','));
        if (!EAT(']')) return false;
    } while (EAT(','));
    return EAT('}') && p == end && l->v1;
#undef EAT
}

static void path(char out[96], const char *ext) { snprintf(out, 96, "%s/devices.json%s", s_root, ext); }

void ble_store_load(const char *root)
{
    char f[96];
    struct stat st;
    list_t l = {.disc = BLE_DISC_HA | BLE_DISC_HOMED}; // unknown: assume announced
    s_dirty = s_failed = s_unread = false;
    s_disc = 0;
    s_root[0] = 0;
    if (!root || !root[0]) return;
    if (strlen(root) >= sizeof(s_root)) { s_unread = s_failed = true; return; }
    strcpy(s_root, root);
    path(f, "");
    errno = 0;
    if (stat(f, &st))
    {
        s_unread = s_failed = errno != ENOENT && errno != ENOTDIR;
        return;
    }
    FILE *h = fopen(f, "rb");
    char *b = h && st.st_size <= FILE_MAX ? malloc(st.st_size + 1) : NULL;
    const bool ok = b && fread(b, 1, st.st_size, h) == (size_t)st.st_size;
    if (h) fclose(h);
    if (ok)
    {
        b[st.st_size] = 0;
        if (!parse(b, &l, false)) ESP_LOGE(TAG, "%s is damaged, %d devices read", f, l.n);
        s_disc = l.disc;
        ble_dev_swap(&l.p, &l.n);
        ble_dev_free_list(l.p, l.n);
    }
    else
    {
        ESP_LOGE(TAG, "%s cannot be read", f);
        s_unread = s_failed = true;
    }
    free(b);
}

const char *ble_store_save(void)
{
    char tmp[96], f[96];
    ble_out_t o = {0};
    const ble_dev_t *d;
    if (!s_root[0] && !s_unread) { s_dirty = false; return NULL; }
    if (s_unread) return "noStorage";
    path(tmp, ".tmp");
    path(f, "");
    mkdir(s_root, 0775);
    FILE *h = fopen(tmp, "wb");
    bool ok = h != NULL;
    ble_out_fmt(&o, "{\"v\":1,\"disc\":%u,\"devices\":[", s_disc);
    for (int i = 0; ok && !o.fail && (d = ble_dev_at(i)); i++)
    {
        if (i) ble_out_raw(&o, ",");
        dev_json(&o, d);
        ok = !o.fail && fwrite(o.p, 1, o.n, h) == o.n;
        o.n = 0;
    }
    ble_out_raw(&o, "]}");
    ok = ok && !o.fail && fwrite(o.p, 1, o.n, h) == o.n && !fflush(h) && !fsync(fileno(h));
    const bool mem = o.fail;
    free(o.p);
    if (h && fclose(h)) ok = false;
    if (ok && rename(tmp, f)) ok = false;
    s_failed = !ok;
    if (ok) { s_dirty = false; return NULL; }
    if (h) unlink(tmp);
    ESP_LOGE(TAG, "%s not written", f);
    return mem ? "noMem" : "noStorage";
}

void ble_store_dirty(void)
{
    if (s_dirty) return;
    s_dirty = true;
    s_save_ms = ble_now_ms() + SAVE_MS;
}
void ble_store_tick(void)
{
    if (s_dirty && (int32_t)(ble_now_ms() - s_save_ms) >= 0 && ble_store_save()) s_save_ms = ble_now_ms() + RETRY_MS;
}
bool ble_store_failed(void) { return s_failed; }
uint8_t ble_store_disc(void) { return s_disc; }
void ble_store_set_disc(uint8_t bits)
{
    if (bits == s_disc) return;
    s_disc = bits;
    if (ble_store_save()) ble_store_dirty();
}

// ---- backup ----
typedef struct { const char *root, *json; char *out; esp_err_t err; } backup_t;

static void export_(void *arg)
{
    backup_t *b = arg;
    ble_out_t o = {0};
    const ble_dev_t *d;
    ble_out_raw(&o, "{\"v\":1,\"devices\":[");
    for (int i = 0, k = 0; (d = ble_dev_at(i)); i++)
    {
        if (d->gone) continue;
        if (k++) ble_out_raw(&o, ",");
        dev_json(&o, d);
    }
    ble_out_raw(&o, "]}");
    if (o.fail || !ble_dev_count(false)) free(o.p);
    else b->out = o.p;
}

// Builds the new table next to the old one: when anything fails, the old one stays
static void import_(void *arg)
{
    backup_t *b = arg;
    list_t l = {0};
    ble_dev_t *d;
    int gone = 0;
    b->err = ESP_ERR_INVALID_ARG;
    if (b->json && !parse(b->json, &l, true)) goto fail;
    for (int i = 0; i < l.n; i++)
        if (l.p[i]->gone) goto fail; // not from a backup
    if (l.n > CONFIG_XZG_BLE_PARSE_MAX_DEV) goto fail;
    b->err = ESP_ERR_NO_MEM;
    const int fresh = l.n;
    for (int i = 0; (d = ble_dev_at(i)); i++)
    {
        ble_dev_t *n = NULL;
        for (int k = 0; k < fresh && !n; k++)
            if (!memcmp(l.p[k]->mac, d->mac, 6)) n = l.p[k];
        if (n) // keeps its values and its place at the MQTT side
        {
            for (int k = 0; k < d->n; k++)
            {
                ble_slot_t *v = ble_slot(n->v, &n->n, d->v[k].prop, d->v[k].inst, NULL);
                if (v && !d->gone) *v = d->v[k];
            }
            n->ha = d->ha;
            n->homed = d->homed;
            if (d->gone) continue;
            memcpy(n->text, d->text, sizeof(n->text));
            n->seen = d->seen;
            n->online = d->online && n->enabled;
            n->enc = d->enc;
            n->rssi = d->rssi;
            n->seen_ms = d->seen_ms;
            n->off_ms = d->off_ms;
            n->event_ms = d->event_ms;
            n->due = d->due;
            n->pub_ms = d->pub_ms;
            if (n->has_key == d->has_key && !memcmp(n->key, d->key, sizeof(n->key))) n->counter = d->counter;
            continue;
        }
        ble_dev_t **q = realloc(l.p, (l.n + 1) * sizeof(*q));
        if (!q) goto fail;
        l.p = q;
        if (!(n = ble_dev_alloc(d->mac))) goto fail;
        l.p[l.n++] = n;
        strcpy(n->name, d->name);
        strcpy(n->model, d->model);
        n->fmt = d->fmt;
        n->n = d->n;
        for (int k = 0; k < d->n; k++) n->v[k] = (ble_slot_t){.prop = d->v[k].prop, .inst = d->v[k].inst};
        n->gone = true;
        n->ha = d->ha;
        n->homed = d->homed;
        gone += !d->gone;
    }
    ble_dev_swap(&l.p, &l.n);
    if (ble_store_save())
    {
        ble_dev_swap(&l.p, &l.n);
        b->err = ESP_FAIL;
        goto fail;
    }
    b->err = ESP_OK;
    for (int i = 0; ble_started() && (d = ble_dev_at(i)); i++)
    {
        if (!d->gone)
        {
            ble_mqtt_due(d, BLE_DUE_CONFIG | (d->enabled && !d->seen ? 0 : BLE_DUE_AVAIL));
            ble_dev_web(d);
        }
        else if (gone && ble_cfg()->notify)
        {
            char mac[18], js[48];
            ble_mac_str(mac, d->mac);
            snprintf(js, sizeof(js), "{\"mac\":\"%s\",\"gone\":true}", mac);
            ble_cfg()->notify("ble_dev", js);
        }
    }
fail:
    ble_dev_free_list(l.p, l.n);
}

static void backup(void (*fn)(void *), backup_t *b)
{
    if (ble_started())
    {
        const esp_err_t e = ble_run(fn, b);
        if (e != ESP_OK) b->err = e;
        return;
    }
    static atomic_bool busy; // backup and ble_mqtt_offline() come from different tasks
    while (atomic_exchange(&busy, true)) usleep(10000);
    ble_store_load(b->root); // the parser is off: the table is only borrowed
    if (s_unread) b->err = ESP_FAIL;
    else fn(b);
    list_t l = {0};
    ble_dev_swap(&l.p, &l.n);
    ble_dev_free_list(l.p, l.n);
    busy = false;
}
static void offline_(void *arg)
{
    const ble_dev_t *d;
    for (int i = 0; (d = ble_dev_at(i)); i++)
        if (!d->gone && !ble_mqtt_dev_offline(d)) return;
    ((backup_t *)arg)->err = ESP_OK;
}
bool ble_mqtt_offline(const char *root)
{
    backup_t b = {.root = root, .err = ESP_FAIL};
    if (!ble_started()) backup(offline_, &b);
    return b.err == ESP_OK;
}
char *xzg_ble_export(const char *root)
{
    backup_t b = {.root = root};
    backup(export_, &b);
    return b.out;
}
esp_err_t xzg_ble_import(const char *root, const char *json)
{
    backup_t b = {.root = root, .json = json};
    backup(import_, &b);
    return b.err;
}
