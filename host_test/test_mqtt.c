// mqtt/ and api/ against a small core and broker in this file. Run: host_test/run_mqtt.sh
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ble_disc.h"
#include "ble_http.h"

static int s_fail, s_count;
#define OK(c) do { s_count++; if (!(c)) { s_fail++; printf("%s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
#define EQ(a, b) do { const char *x_ = (a), *y_ = (b); s_count++; if (!x_ || strcmp(x_, y_)) { s_fail++; printf("%s:%d: %s\n   want %s\n", __FILE__, __LINE__, x_ ? x_ : "(none)", y_); } } while (0)

void ble_mqtt_reset(void);
void ble_disc_reset(void);
bool ble_ccm_decrypt(const uint8_t *k, const uint8_t *n, size_t nl, const uint8_t *a, size_t al, const uint8_t *in, size_t l, const uint8_t *t, uint8_t *out) { return false; }

// ---- core ----
static ble_dev_t s_dev[40];
static int s_n;
static uint32_t s_now;
static uint8_t s_disc;
static xzg_ble_config_t s_cfg = {.pub_s = 10};
ble_dev_t *ble_dev_at(int i) { return i < s_n ? &s_dev[i] : NULL; }
uint8_t ble_store_disc(void) { return s_disc; }
void ble_store_set_disc(uint8_t b) { s_disc = b; }
const xzg_ble_config_t *ble_cfg(void) { return &s_cfg; }
uint32_t ble_now_ms(void) { return s_now; }

// ---- broker: log of all messages, retained ones ----
static struct { char topic[160]; char *data; int qos; } s_ret[400];
static struct { char topic[160], data[200]; int retain; uint32_t ms; } s_log[4000];
static int s_nret, s_nlog;
static bool s_offline, s_ha = true, s_homed = true;
static const char *s_hap = "homeassistant", *s_homedp = "homed";
static int m_pub(const char *t, const char *d, int len, int qos, int retain)
{
    if (s_offline) return -1;
    assert((int)strlen(d) == len && s_nlog < 4000);
    snprintf(s_log[s_nlog].topic, 160, "%s", t);
    snprintf(s_log[s_nlog].data, 200, "%s", d);
    s_log[s_nlog].ms = s_now;
    s_log[s_nlog++].retain = retain;
    if (!retain) return 0;
    int i = 0;
    while (i < s_nret && strcmp(s_ret[i].topic, t)) i++;
    if (i == s_nret) { assert(i < 400); s_nret++; }
    free(s_ret[i].data);
    snprintf(s_ret[i].topic, 160, "%s", t);
    s_ret[i].data = len ? strdup(d) : NULL;
    s_ret[i].qos = qos;
    return 0;
}
static const char *ret(const char *t)
{
    for (int i = 0; i < s_nret; i++)
        if (!strcmp(s_ret[i].topic, t)) return s_ret[i].data;
    return NULL;
}
static int retained(const char *prefix)
{
    int n = 0;
    for (int i = 0; i < s_nret; i++) n += s_ret[i].data && !strncmp(s_ret[i].topic, prefix, strlen(prefix));
    return n;
}
static int logged(const char *topic) // messages since the last clear
{
    int n = 0;
    for (int i = 0; i < s_nlog; i++) n += strstr(s_log[i].topic, topic) != NULL;
    return n;
}
static const char *last(void) { return s_nlog ? s_log[s_nlog - 1].data : NULL; }
static const char *m_base(void) { return "XZG"; }
static const char *m_id(void) { return "XZG-1A2B"; }
static bool m_ha(void) { return s_ha; }
static bool m_homed(void) { return s_homed; }
static const char *m_hap(void) { return s_hap; }
static const char *m_homedp(void) { return s_homedp; }
static const ble_mqtt_io_t IO = {m_pub, m_base, m_id, m_ha, m_hap, m_homed, m_homedp};

static void run(uint32_t ms)
{
    for (uint32_t end = s_now + ms; s_now < end; s_now += 100) ble_mqtt_tick();
}
static ble_dev_t *add(const char *name, const char *model, uint8_t fmt)
{
    ble_dev_t *d = &s_dev[s_n];
    *d = (ble_dev_t){.mac = {0xA4, 0xC1, 0x38, 1, 2, 3 + s_n}, .fmt = fmt, .enabled = true, .seen = true, .online = true, .rssi = -67};
    snprintf(d->id, sizeof(d->id), "a4c1380102%02x", 3 + s_n++);
    snprintf(d->name, sizeof(d->name), "%s", name);
    snprintf(d->model, sizeof(d->model), "%s", model);
    return d;
}
static void val(ble_dev_t *d, uint8_t prop, uint8_t inst, bool known, int32_t raw) { d->v[d->n++] = (ble_slot_t){prop, inst, known, raw}; }
static void reset(void) // power on with an empty broker
{
    ble_mqtt_reset();
    ble_disc_reset();
    for (int i = 0; i < s_nret; i++) free(s_ret[i].data);
    memset(s_ret, 0, sizeof(s_ret));
    s_nret = s_nlog = s_n = s_disc = 0;
    s_offline = false;
    s_ha = s_homed = true;
    s_hap = "homeassistant";
    s_homedp = "homed";
    s_now += 100000;
}

// ---- golden files ----
static void file(const char *name, const char *got)
{
    FILE *f = fopen(name, "w");
    assert(f);
    fprintf(f, "%s\n", got);
    fclose(f);
}
static void golden(const char *name, const char *got)
{
    char p[96];
    static char b[16384];
    snprintf(p, sizeof(p), "golden/%s.json", name);
    if (getenv("UPDATE")) file(p, got);
    FILE *f = fopen(p, "r");
    size_t n = f ? fread(b, 1, sizeof(b) - 1, f) : 0;
    if (f) fclose(f);
    b[n ? n - 1 : 0] = 0;
    EQ(got, b);
}
static const ble_disc_ctx_t C = {"XZG", "XZG-1A2B"};
static void out(void (*save)(const char *, const char *), const char *name, const ble_dev_t *d)
{
    char p[96];
    ble_out_t o = {0};
    const bool g = save == golden;
    ble_ha_dev(&o, d, &C);
    snprintf(p, sizeof(p), g ? "%s_ha" : "build/all_%s_ha.json", name);
    save(p, o.p);
    o.n = 0;
    ble_homed_dev(&o, d, &C);
    snprintf(p, sizeof(p), g ? "%s_homed" : "build/all_%s_homed.json", name);
    save(p, o.p);
    o.n = 0;
    ble_out_state(&o, d);
    snprintf(p, sizeof(p), g ? "%s_state" : "build/all_%s_state.json", name);
    save(p, o.p);
    free(o.p);
}
static void t_golden(void)
{
    reset();
    ble_dev_t *d = add("Kitchen", "LYWSD03MMC", BLE_FMT_PVVX);
    val(d, BLE_P_TEMPERATURE, 1, true, 2140); val(d, BLE_P_HUMIDITY, 1, true, 4800); val(d, BLE_P_BATTERY, 1, true, 87); val(d, BLE_P_VOLTAGE, 1, true, 2950);
    out(golden, "thermometer", d);
    d = add("Front \"door\"", "", BLE_FMT_BTHOME);
    val(d, BLE_P_DOOR, 1, true, 1); val(d, BLE_P_BUTTON, 1, false, 0); val(d, BLE_P_BUTTON, 2, true, BLE_EV_DOUBLE); val(d, BLE_P_DIMMER, 1, true, BLE_EVENT(BLE_EV_LEFT, 3));
    out(golden, "door_buttons", d);
    d = add("Scale", "XMTZC05HM", BLE_FMT_SCALE2);
    val(d, BLE_P_WEIGHT, 1, true, 7435); val(d, BLE_P_IMPEDANCE, 1, true, 503); val(d, BLE_P_BODY_FAT, 1, true, 187);
    out(golden, "scale", d);
    d = add("Beacon", "", BLE_FMT_IBEACON);
    strcpy(d->text, "f7826da6-4fa2-4e98-8024-bc5b71e0893e");
    val(d, BLE_P_PRESENCE, 1, true, 1); val(d, BLE_P_UUID, 1, true, 0); val(d, BLE_P_MAJOR, 1, true, 1); val(d, BLE_P_MINOR, 1, true, 2);
    val(d, BLE_P_TX_POWER, 1, true, -59); val(d, BLE_P_DISTANCE, 1, true, 1250);
    out(golden, "ibeacon", d);
    d = add("Kinds", "", BLE_FMT_BTHOME); // one of each kind and state class, second values, unknown ones
    strcpy(d->text, "hello");
    val(d, BLE_P_TEMPERATURE, 1, true, -5); val(d, BLE_P_TEMPERATURE, 2, false, 0); val(d, BLE_P_ENERGY, 1, true, 1234567); val(d, BLE_P_VOLUME, 1, true, 1250);
    val(d, BLE_P_OPENING, 1, false, 0); val(d, BLE_P_COMMAND, 1, true, BLE_EVENT(BLE_EV_STEP_UP, 2)); val(d, BLE_P_TEXT, 1, true, 0);
    val(d, BLE_P_TIMESTAMP, 1, true, 1798358400); val(d, BLE_P_FIRMWARE, 1, true, 0x010203);
    out(golden, "kinds", d);
}
static void t_table(void) // every row, as first and second value, known and unknown
{
    reset();
    for (int from = 1, file_no = 1; from < BLE_P_COUNT_; file_no++)
    {
        char n[8];
        s_n = file_no; // own MAC for the test with real systems
        ble_dev_t *d = add("Table", "", BLE_FMT_BTHOME);
        strcpy(d->text, "text");
        for (; from < BLE_P_COUNT_ && d->n < BLE_VALUES_MAX; from++)
        {
            if (from == BLE_P_RSSI) continue;
            const uint8_t k = ble_prop(from)->kind;
            val(d, from, 1, true, k == BLE_K_BIN ? 1 : k == BLE_K_EVENT ? __builtin_ctz(ble_event_mask(from)) : k == BLE_K_TIME ? 1798358400 : 12345);
        }
        snprintf(n, sizeof(n), "%d", file_no);
        out(file, n, d);
        for (int i = 0; i < d->n; i++) { d->v[i].inst = 2; d->v[i].known = false; }
        snprintf(n, sizeof(n), "%db", file_no);
        out(file, n, d);
    }
    // the longest names
    s_n = 0;
    ble_dev_t *d = add("", "", BLE_FMT_BTHOME);
    memset(d->name, '"', sizeof(d->name) - 1);
    out(file, "long", d);
}

#define HA "homeassistant/device/XZG-1A2B-ble_a4c138010203/config"
#define HOMED "homed/custom/ble_xzg-1a2b_a4c138010203"
#define DEV "XZG/ble/a4c138010203/"
static void t_state(void)
{
    reset();
    ble_dev_t *d = add("Kitchen", "", BLE_FMT_BTHOME);
    val(d, BLE_P_TEMPERATURE, 1, true, 2140); val(d, BLE_P_BUTTON, 1, false, 0);
    ble_mqtt_due(d, BLE_DUE_STATE | BLE_DUE_AVAIL);
    run(500);
    OK(!s_nlog); // never connected
    ble_mqtt_on_connect();
    run(100);
    EQ(ret(DEV "state"), "{\"rssi\":-67,\"temperature\":21.4,\"button\":\"idle\"}");
    EQ(ret(DEV "avail"), "online");
    run(2000);
    s_nlog = 0;
    // pub_s
    d->v[0].raw = 2150;
    ble_mqtt_due(d, BLE_DUE_STATE);
    run(1000);
    OK(logged("/state") == 0);
    run(8000);
    OK(logged("/state") == 1);
    EQ(ret(DEV "state"), "{\"rssi\":-67,\"temperature\":21.5,\"button\":\"idle\"}");
    // the same press twice: own topic each time, the state is not retained while it is shown
    s_nlog = 0;
    for (int i = 0; i < 2; i++)
    {
        d->v[1].known = true;
        d->v[1].raw = BLE_EV_PRESS;
        ble_mqtt_event(d, &d->v[1]);
        EQ(s_log[s_nlog - 1].topic, DEV "event/button");
        EQ(last(), "{\"event_type\":\"press\"}");
        OK(!s_log[s_nlog - 1].retain);
        ble_mqtt_due(d, BLE_DUE_STATE | BLE_DUE_NOW);
        run(100);
        EQ(last(), "{\"rssi\":-67,\"temperature\":21.5,\"button\":\"press\"}");
        OK(!s_log[s_nlog - 1].retain);
        d->v[1].known = false;
        ble_mqtt_due(d, BLE_DUE_STATE | BLE_DUE_NOW);
        run(100);
        EQ(ret(DEV "state"), last());
        EQ(last(), "{\"rssi\":-67,\"temperature\":21.5,\"button\":\"idle\"}");
    }
    OK(s_nlog == 6);
    const ble_slot_t dim = {BLE_P_DIMMER, 2, true, BLE_EVENT(BLE_EV_LEFT, -3)};
    ble_mqtt_event(d, &dim);
    EQ(s_log[s_nlog - 1].topic, DEV "event/dimmer_2");
    EQ(last(), "{\"event_type\":\"rotate_left\",\"steps\":-3}");
    // connection lost: the event is dropped, the state is sent later
    s_offline = true;
    s_nlog = 0;
    ble_mqtt_event(d, &dim);
    ble_mqtt_due(d, BLE_DUE_STATE | BLE_DUE_NOW);
    run(3000);
    s_offline = false;
    run(1500);
    OK(s_nlog == 1 && logged("/state") == 1);
    // offline, disabled, enabled
    d->online = false;
    ble_mqtt_due(d, BLE_DUE_AVAIL);
    run(100);
    EQ(ret(DEV "avail"), "offline");
    d->online = true;
    d->enabled = false;
    ble_mqtt_due(d, BLE_DUE_CONFIG);
    run(100);
    EQ(ret(DEV "avail"), "offline");
    s_nlog = 0;
    ble_mqtt_event(d, &dim);
    ble_mqtt_due(d, BLE_DUE_STATE | BLE_DUE_NOW);
    run(1000);
    OK(!s_nlog);
    d->enabled = true;
    ble_mqtt_due(d, BLE_DUE_CONFIG);
    run(100);
    EQ(ret(DEV "avail"), "online");
}
static void t_restart(void)
{
    reset();
    ble_dev_t *d = add("Kitchen", "", BLE_FMT_BTHOME), *b = add("Beacon", "", BLE_FMT_IBEACON);
    d->seen = d->online = b->seen = b->online = false;
    val(d, BLE_P_TEMPERATURE, 1, false, 0);
    val(b, BLE_P_PRESENCE, 1, false, 0);
    ble_mqtt_on_connect();
    run(3000);
    OK(logged("XZG/ble/") == 0 && ret(HA)); // the retained state of the last run stays, the entities are complete
    ble_mqtt_due(d, BLE_DUE_AVAIL);         // avail_min is over
    b->v[0].known = true;
    ble_mqtt_due(b, BLE_DUE_STATE | BLE_DUE_NOW);
    run(200);
    EQ(ret(DEV "avail"), "offline");
    OK(!ret(DEV "state"));
    EQ(ret("XZG/ble/a4c138010204/avail"), "online");
    EQ(ret("XZG/ble/a4c138010204/state"), "{\"rssi\":null,\"presence\":false}");
    ble_mqtt_reset(); // the host started without the parser
    EQ(ret("XZG/ble/a4c138010204/avail"), "online");
    OK(ble_mqtt_dev_offline(b));
    EQ(ret("XZG/ble/a4c138010204/avail"), "offline");
    s_offline = true;
    OK(!ble_mqtt_dev_offline(b));
    s_offline = false;
    ble_mqtt_on_connect();
    run(3000);
    s_nlog = 0;
    ble_mqtt_on_connect(); // the broker may have forgotten everything
    run(3000);
    OK(logged("/avail") == 2 && logged("/state") == 2 && logged("/config") == 2 && logged("homed/") == 2);
}
static void t_discovery(void)
{
    reset();
    ble_dev_t *d = add("Kitchen", "", BLE_FMT_BTHOME);
    val(d, BLE_P_TEMPERATURE, 1, true, 2140);
    ble_mqtt_on_connect();
    run(1000);
    OK(ret(HA) && ret(HOMED) && s_disc == (BLE_DISC_HA | BLE_DISC_HOMED));
    // a new value: one config after 3 s of rest
    s_nlog = 0;
    val(d, BLE_P_HUMIDITY, 1, true, 4800);
    ble_mqtt_due(d, BLE_DUE_CONFIG);
    run(2000);
    val(d, BLE_P_BATTERY, 1, true, 87);
    ble_mqtt_due(d, BLE_DUE_CONFIG);
    run(2900);
    OK(!logged("/config"));
    run(1000);
    OK(logged("/config") == 1 && logged("homed/custom") == 1 && strstr(ret(HA), "\"battery\":{") && strstr(ret(HOMED), "\"battery\","));
    int at = 0, cfg = 0; // the state again after the definition of HOMEd
    for (int i = 0; i < s_nlog; i++) { if (strstr(s_log[i].topic, "homed/")) cfg = i; if (strstr(s_log[i].topic, "/state")) at = i; }
    OK(at > cfg);
    // Home Assistant restarted
    s_nlog = 0;
    ble_mqtt_on_ha_birth();
    run(1000);
    OK(logged("/config") == 1 && logged("homed/custom") == 0);
    // other prefix: cleared under the old one first
    s_nlog = 0;
    s_hap = "ha2";
    run(1000);
    OK(!ret(HA) && ret("ha2/device/XZG-1A2B-ble_a4c138010203/config") && s_nlog == 2);
    // switched off
    s_ha = s_homed = false;
    run(1000);
    OK(!retained("ha2/") && !retained("homed/") && !s_disc);
    s_nlog = 0;
    ble_mqtt_due(d, BLE_DUE_CONFIG);
    run(5000);
    OK(!logged("/config") && !logged("homed/")); // nothing to clear
    // announced in the last run, switched off before the restart
    s_disc = BLE_DISC_HA;
    ble_disc_reset();
    ble_mqtt_reset();
    s_nlog = 0;
    ble_mqtt_on_connect();
    run(1000);
    OK(logged("ha2/device") == 1 && !logged("homed/") && !s_disc);
    // failed publishes are repeated, no more than one per second
    s_ha = true;
    s_offline = true;
    run(3000);
    OK(!ret("ha2/device/XZG-1A2B-ble_a4c138010203/config"));
    s_offline = false;
    run(1500);
    OK(ret("ha2/device/XZG-1A2B-ble_a4c138010203/config"));
}
static void drop(int i) // what the core does after ble_mqtt_gone()
{
    memmove(&s_dev[i], &s_dev[i + 1], sizeof(s_dev[0]) * (s_n - i - 1));
    s_n--;
}
static void t_gone(void)
{
    reset();
    ble_dev_t *d = add("Kitchen", "", BLE_FMT_BTHOME);
    add("Other", "", BLE_FMT_BTHOME);
    val(d, BLE_P_TEMPERATURE, 1, true, 2140);
    OK(!ble_mqtt_gone(d)); // not connected yet: later
    ble_mqtt_on_connect();
    run(2000);
    OK(retained("XZG/ble/a4c138010203/") == 2 && retained("XZG/ble/a4c138010204/") == 2 && ret(HA) && ret(HOMED));
    d->gone = true;
    s_offline = true;
    OK(!ble_mqtt_gone(d));
    s_offline = false;
    OK(!ble_mqtt_gone(d)); // waits before the next try
    // both switches off while it waits: its configs go too, and the bits stay until then
    s_ha = s_homed = false;
    run(1500);
    OK(s_disc == 3 && ret(HA));
    OK(ble_mqtt_gone(d));
    for (int i = 0; i < s_nret; i++)
        if (!s_ret[i].data) OK(s_ret[i].qos == 1);
    drop(0);
    run(500);
    OK(!s_disc && !retained("homeassistant/") && !retained("homed/") && !retained("XZG/ble/a4c138010203/") && retained("XZG/ble/a4c138010204/") == 2);
}
static void t_many(void) // rates with a full table
{
    reset();
    while (s_n < 32) val(add("Sensor", "", BLE_FMT_BTHOME), BLE_P_TEMPERATURE, 1, true, 2140);
    ble_mqtt_on_connect();
    run(30000);
    OK(retained("XZG/ble/") == 64 && retained("homeassistant/") == 32 && retained("homed/") == 32);
    uint32_t cfg = 0;
    for (int i = 0, same = 0; i < s_nlog; i++)
    {
        same = i && s_log[i].ms == s_log[i - 1].ms ? same + 1 : 1;
        OK(same <= 10);
        if (strncmp(s_log[i].topic, "ho", 2)) continue;
        OK(!cfg || s_log[i].ms - cfg >= 200);
        cfg = s_log[i].ms;
    }
    for (int i = 0; i < 32; i++) ble_mqtt_due(&s_dev[i], BLE_DUE_STATE);
    s_nlog = 0;
    run(1000);
    OK(logged("/state") == 32);
}

// ---- REST ----
static httpd_uri_t s_get, s_post;
static char s_resp[512], s_stat[40], s_cmd[1200];
static const char *s_body, *s_reason;
static esp_err_t s_err;
static bool s_nomem;
esp_err_t httpd_register_uri_handler(httpd_handle_t s, const httpd_uri_t *u) { *(u->method == HTTP_GET ? &s_get : &s_post) = *u; return 0; }
esp_err_t httpd_resp_set_type(httpd_req_t *r, const char *t) { return 0; }
esp_err_t httpd_resp_set_hdr(httpd_req_t *r, const char *k, const char *v) { return 0; }
esp_err_t httpd_resp_set_status(httpd_req_t *r, const char *s) { snprintf(s_stat, sizeof(s_stat), "%s", s); return 0; }
esp_err_t httpd_resp_sendstr_chunk(httpd_req_t *r, const char *s) { if (s) strcat(s_resp, s); return 0; }
esp_err_t httpd_resp_sendstr(httpd_req_t *r, const char *s) { strcat(s_resp, s); return 0; }
int httpd_req_recv(httpd_req_t *r, char *b, size_t n)
{
    if (!s_body) return -1;
    if (n > 7) n = 7; // in pieces
    memcpy(b, s_body, n);
    s_body += n;
    return n;
}
esp_err_t xzg_ble_command(const char *name, const char *json, int len, ble_reply_t *reply)
{
    *reply = (ble_reply_t){.json = s_err || s_nomem ? NULL : strdup("{}"), .reason = s_reason};
    snprintf(s_cmd, sizeof(s_cmd), "%s %.*s", name, len, json ? json : "");
    return s_err;
}
void xzg_ble_reply_free(ble_reply_t *r) { free(r->json); r->json = NULL; }
static const char *http(const char *uri, const char *body, bool send)
{
    httpd_req_t r = {uri, body ? strlen(body) : 0};
    s_body = send ? body : NULL;
    s_resp[0] = s_cmd[0] = 0;
    strcpy(s_stat, "200");
    const esp_err_t e = (body ? s_post : s_get).handler(&r);
    return e ? "closed" : s_stat;
}
static void t_http(void)
{
    static const char *const CODE[][2] = {{"notFound", "404"}, {"unknownCmd", "404"}, {"exists", "409"}, {"full", "409"}, {"notRunning", "409"}, {"tooLong", "413"},
                                          {"noStorage", "507"}, {"noMem", "500"}, {"badJson", "400"}, {"badMac", "400"}, {"badName", "400"}, {"badKey", "400"}, {"badBody", "400"}};
    static char big[BLE_JSON_MAX + 2];
    ble_http_register(NULL, NULL);
    EQ(http("/api/ble/status", NULL, true), "200"); EQ(s_cmd, "status "); EQ(s_resp, "{}");
    EQ(http("/api/ble/nearby?x=1", NULL, true), "200"); EQ(s_cmd, "nearby ");
    EQ(http("/api/ble/devices", NULL, true), "200"); EQ(s_cmd, "devices ");
    EQ(http("/api/ble/delete", NULL, true), "404 Not Found"); EQ(s_cmd, ""); // a change needs POST
    EQ(s_resp, "{\"event\":\"error\",\"cmd\":\"http\",\"reason\":\"unknownCmd\"}");
    EQ(http("/api/ble/add", "{\"mac\":\"A4:C1:38:01:02:03\"}", true), "200"); EQ(s_cmd, "add {\"mac\":\"A4:C1:38:01:02:03\"}");
    EQ(http("/api/ble/add", "{\"mac\":\"A4:C1:38:01:02:03\"}", false), "closed"); EQ(s_cmd, "");
    EQ(http("/api/ble/averyveryverylongname", "{}", true), "200"); EQ(s_cmd, " {}"); // the command layer answers unknownCmd
    memset(big, ' ', sizeof(big) - 1);
    EQ(http("/api/ble/set", big, true), "413 Payload Too Large"); EQ(s_cmd, "");
    big[BLE_JSON_MAX] = 0;
    EQ(http("/api/ble/set", big, true), "200");
    for (size_t i = 0; i < sizeof(CODE) / sizeof(CODE[0]); i++)
    {
        s_reason = CODE[i][0];
        OK(!strncmp(http("/api/ble/set", "{}", true), CODE[i][1], 3));
    }
    s_reason = NULL;
    s_err = ESP_ERR_INVALID_STATE;
    EQ(http("/api/ble/status", NULL, true), "409 Conflict"); EQ(s_resp, "{\"event\":\"error\",\"cmd\":\"http\",\"reason\":\"notRunning\"}");
    s_err = 0;
    s_nomem = true;
    EQ(http("/api/ble/status", NULL, true), "500 Internal Server Error");
}

int main(void)
{
    ble_mqtt_set_io(&IO);
    t_golden(); t_table(); t_state(); t_restart(); t_discovery(); t_gone(); t_many(); t_http();
    reset();
    printf("mqtt: %d checks, %d failed\n", s_count, s_fail);
    return s_fail != 0;
}
