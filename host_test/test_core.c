// Core of the parser: table, repeats, timeouts, store, commands, nearby, backup
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "ble_core.h"
#include "ble_mqtt.h"

// ---- what ble_task.c and mqtt/ do on the board ----
static uint32_t now = 1000;
static xzg_ble_config_t cfg;
static bool started, searching, mqtt_up;
static int lock, fail_write, fail_rename, saves;
static char log_[8192]; // everything that left the core
static int n_status;
static void put_(const char *s) { assert(strlen(log_) + strlen(s) + 2 < sizeof(log_)); strcat(strcat(log_, s), "|"); }
#define LOG(want) do { if (strcmp(log_, want)) { printf("line %d\n  got  %s\n  want %s\n", __LINE__, log_, want); abort(); } log_[0] = 0; } while (0)
#define HAS(s) assert(strstr(log_, s))
#define HASNT(s) assert(!strstr(log_, s))

const xzg_ble_config_t *ble_cfg(void) { return &cfg; }
uint32_t ble_now_ms(void) { return now; }
void ble_lock(void) { assert(!lock++); }
void ble_unlock(void) { assert(!--lock); }
bool ble_started(void) { return started; }
bool ble_running(void) { return started; }
const char *ble_scan_err(void) { return NULL; }
void ble_scan_search(bool on) { searching = on; }
esp_err_t ble_run(void (*fn)(void *), void *arg)
{
    if (!started) return ESP_ERR_INVALID_STATE;
    fn(arg);
    return ESP_OK;
}
size_t t_fwrite(const void *p, size_t s, size_t n, FILE *f) { return fail_write ? 0 : fwrite(p, s, n, f); }
int t_rename(const char *a, const char *b) { saves++; return fail_rename ? -1 : rename(a, b); }

void ble_mqtt_due(ble_dev_t *d, uint8_t w)
{
    char b[64];
    if (!w) return;
    snprintf(b, sizeof(b), "due %02x %s%s%s%s", d->mac[5], w & 1 ? "S" : "", w & 2 ? "N" : "", w & 4 ? (d->online ? "A+" : "A-") : "", w & 8 ? "C" : "");
    put_(b);
}
void ble_mqtt_event(const ble_dev_t *d, const ble_slot_t *v)
{
    char b[64];
    snprintf(b, sizeof(b), "ev %s_%u %s", ble_prop(v->prop)->name, v->inst, ble_event_name(v->raw));
    put_(b);
}
bool ble_mqtt_gone(ble_dev_t *d) { if (mqtt_up) put_("cleared"); return mqtt_up; }
void ble_mqtt_tick(void) {}
bool ble_mqtt_dev_offline(const ble_dev_t *d)
{
    char b[32];
    snprintf(b, sizeof(b), "off %02x", d->mac[5]);
    if (mqtt_up) put_(b);
    return mqtt_up;
}
static void on_change(const ble_change_t *c)
{
    char b[128];
    int32_t raw;
    assert(!lock && xzg_ble_get(c->mac, c->prop, c->inst, &raw, NULL) && raw == c->raw);
    snprintf(b, sizeof(b), "ch %s_%u=%d%s%s", ble_prop(c->prop)->name, c->inst, (int)c->raw, c->text ? " " : "", c->text ? c->text : "");
    put_(b);
}
static void on_notify(const char *ev, const char *js)
{
    assert(!lock);
    cJSON *j = cJSON_Parse(js);
    assert(j);
    cJSON_Delete(j);
    if (!strcmp(ev, "ble_status")) { n_status++; return; }
    put_(strstr(js, "\"gone\"") ? js : "web");
}

// ---- decoder: enc, counter (FF = none), off_s, then prop, raw (int32); prop 0 = the rest is text ----
static bool fake(const uint8_t *p, size_t n, ble_decoded_t *o, uint8_t fmt)
{
    if (n < 3) return false;
    o->fmt = fmt;
    o->enc = p[0];
    o->counter = p[1] == 0xFF ? -1 : p[1];
    o->off_s = p[2];
    for (p += 3, n -= 3; n; p += 5, n -= 5)
    {
        if (!p[0]) { ble_put_text(o, BLE_P_TEXT, (const char *)p + 1, n - 1); break; }
        ble_put(o, p[0], ble_u32(p + 1));
    }
    return true;
}
bool ble_dec_bthome(const uint8_t *p, size_t n, const ble_in_t *in, ble_decoded_t *o)
{
    const bool k = fake(p, n, o, BLE_FMT_BTHOME);
    if (k && o->enc) // encrypted: the key is 16 x 11
    {
        o->enc = !in->key ? BLE_ENC_NEED : in->key[15] == 0x11 ? BLE_ENC_OK : BLE_ENC_BAD;
        if (o->enc != BLE_ENC_OK) o->n = 0;
    }
    return k;
}
bool ble_dec_ibeacon(const uint8_t *p, size_t n, const ble_in_t *in, ble_decoded_t *o) { return fake(p, n, o, BLE_FMT_IBEACON); }
bool ble_dec_atc(const uint8_t *p, size_t n, const ble_in_t *in, ble_decoded_t *o) { o->model = "LYWSD03MMC"; return fake(p, n, o, BLE_FMT_PVVX); }
#define NO(x) bool ble_dec_##x(const uint8_t *p, size_t n, const ble_in_t *in, ble_decoded_t *o) { return false; }
bool ble_dec_mibeacon(const uint8_t *p, size_t n, const ble_in_t *in, ble_decoded_t *o) { return fake(p, n, o, BLE_FMT_MIBEACON); }
bool ble_dec_scale2(const uint8_t *p, size_t n, const ble_in_t *in, ble_decoded_t *o) { return fake(p, n, o, BLE_FMT_SCALE2); }
NO(bthome1) NO(bthome1_enc) NO(scale) NO(eddystone) NO(espruino) NO(std_temp) NO(std_hum) NO(std_batt)

enum { BT = 0xFCD2, MI = 0xFE95, SC = 0x181B, ATC = 0x181A, IB = 0x4C };
typedef struct { uint8_t prop; int32_t raw; } pv_t;
static int rssi = -60;
static void send(uint8_t dev, int fmt, int enc, int counter, int off_s, const pv_t *v, int n, const char *text, const char *name)
{
    uint8_t b[128], *p = b, *l;
    const uint8_t mac[6] = {0xA4, 0xC1, 0x38, 1, 2, dev};
    if (fmt)
    {
        l = p++;
        *p++ = fmt == IB ? 0xFF : 0x16;
        *p++ = fmt; *p++ = fmt >> 8; *p++ = enc; *p++ = counter; *p++ = off_s;
        for (int i = 0; i < n; i++)
        {
            *p++ = v[i].prop;
            for (int k = 0; k < 4; k++) *p++ = (uint32_t)v[i].raw >> (8 * k);
        }
        if (text) { *p++ = 0; memcpy(p, text, strlen(text)); p += strlen(text); }
        *l = p - l - 1;
    }
    if (name) { *p++ = strlen(name) + 1; *p++ = 9; memcpy(p, name, strlen(name)); p += strlen(name); }
    ble_dev_adv(mac, rssi, b, p - b);
}
#define V(...) (const pv_t[]){__VA_ARGS__}, sizeof((pv_t[]){__VA_ARGS__}) / sizeof(pv_t)
#define ADV(dev, fmt, counter, ...) send(dev, fmt, 0, counter, 0, V(__VA_ARGS__), NULL, NULL)
static void tick(uint32_t ms) { now += ms; ble_dev_tick(); ble_store_tick(); ble_cmd_tick(); }

static char last[8192];
static const char *cmd(const char *name, const char *js) // reason, or "ok"
{
    ble_reply_t r;
    assert(xzg_ble_command(name, js, js ? strlen(js) : 0, &r) == ESP_OK && r.json);
    snprintf(last, sizeof(last), "%s", r.json);
    cJSON *j = cJSON_Parse(r.json);
    assert(j);
    if (r.reason) assert(!strcmp(cJSON_GetStringValue(cJSON_GetObjectItem(j, "reason")), r.reason) && !strcmp(cJSON_GetStringValue(cJSON_GetObjectItem(j, "event")), "error"));
    cJSON_Delete(j);
    xzg_ble_reply_free(&r);
    return r.reason ? r.reason : "ok";
}
#define CMD(name, js, want) do { const char *g = cmd(name, js); if (strcmp(g, want)) { printf("line %d: %s, want %s: %s\n", __LINE__, g, want, last); abort(); } } while (0)
#define LAST(s) do { if (!strstr(last, s)) { printf("line %d: no %s in %s\n", __LINE__, s, last); abort(); } } while (0)
#define M(x) "\"mac\":\"A4:C1:38:01:02:" x "\""

static char dir[] = "/tmp/ble_core_XXXXXX", root[64], file[96];
static char *slurp(void)
{
    static char b[65536];
    FILE *f = fopen(file, "rb");
    if (!f) return NULL;
    b[fread(b, 1, sizeof(b) - 1, f)] = 0;
    fclose(f);
    return b;
}
static void spit(const char *s) { mkdir(root, 0775); FILE *f = fopen(file, "wb"); fputs(s, f); fclose(f); }
static void drop(void)
{
    ble_dev_t **p = NULL;
    int n = 0;
    ble_dev_swap(&p, &n);
    ble_dev_free_list(p, n);
    ble_cmd_reset();
    started = false;
}
static void boot(void)
{
    drop();
    cfg = (xzg_ble_config_t){.root = root, .notify = on_notify, .change = on_change};
    ble_store_load(root);
    ble_cmd_reset();
    started = true;
    log_[0] = 0;
}
static void fresh(void) { unlink(file); boot(); }
static const uint8_t A[6] = {0xA4, 0xC1, 0x38, 1, 2, 3};

static void t_values(void)
{
    int32_t raw;
    uint32_t age;
    fresh();
    ADV(3, BT, 1, {BLE_P_TEMPERATURE, 2140});
    LOG(""); // not added
    CMD("add", "{" M("03") "}", "ok");
    LAST("\"name\":\"a4c138010203\",\"fmt\":\"generic\"");
    LAST("\"rssi\":null,\"age\":null");
    LOG("due 03 C|");
    ADV(3, BT, 1, {BLE_P_TEMPERATURE, 2140}, {BLE_P_TEMPERATURE, 5}, {BLE_P_DOOR, 1});
    LOG("due 03 C|due 03 SNA+|ch temperature_1=2140|ch temperature_2=5|ch door_1=1|due 03 SN|"); // all of a packet are set before the first callback
    ADV(3, BT, 1, {BLE_P_TEMPERATURE, 9999});
    LOG(""); // repeat by number
    ADV(3, BT, 2, {BLE_P_TEMPERATURE, 2140});
    LOG(""); // the same value
    ADV(3, BT, 3, {BLE_P_TEMPERATURE, 2150});
    LOG("ch temperature_1=2150|due 03 S|");
    now += 7000;
    assert(xzg_ble_get(A, BLE_P_TEMPERATURE, 1, &raw, &age) && raw == 2150 && age == 7 && xzg_ble_online() == 1);
    assert(!xzg_ble_get(A, BLE_P_TEMPERATURE, 3, &raw, NULL) && !xzg_ble_get(A, BLE_P_HUMIDITY, 1, &raw, NULL));
    send(3, BT, 0, 4, 0, NULL, 0, "hello", NULL);
    LOG("due 03 C|ch text_1=0 hello|due 03 S|");
    send(3, BT, 0, 5, 0, NULL, 0, "hello", NULL);
    LOG("");
    send(3, BT, 0, 6, 0, NULL, 0, "bye", NULL);
    LOG("ch text_1=0 bye|due 03 S|");
    send(3, BT, 0, 9, 0, V({BLE_P_HUMIDITY, 1}), "x", NULL);
    log_[0] = 0;
    {   // another kind of text in turn: never under the name of the first one
        ble_slot_t v[BLE_VALUES_MAX] = {{BLE_P_UUID, 1}};
        uint8_t n = 1;
        assert(!ble_slot(v, &n, BLE_P_URL, 1, NULL) && n == 1 && ble_slot(v, &n, BLE_P_UUID, 1, NULL) == v);
    }
    tick(100);
    LOG("web|");
    ADV(3, BT, 7, {BLE_P_TEMPERATURE, 1});
    log_[0] = 0;
    tick(500);
    LOG(""); // once per second
    tick(500);
    LOG("web|");
    // more kinds than there is room for
    for (int i = 1; i <= 20; i++) ADV(3, BT, 10 + i, {i, 1});
    CMD("devices", NULL, "ok");
    assert(ble_dev_at(0)->n == BLE_VALUES_MAX);
    ADV(3, BT, 40, {BLE_P_RSSI, 1}); // never a value of a packet
}

static void t_events(void)
{
    fresh();
    CMD("add", "{" M("03") "}", "ok");
    ADV(3, BT, 1, {BLE_P_BUTTON, 0});
    log_[0] = 0;
    ADV(3, BT, 2, {BLE_P_BUTTON, 0}); // new number: the same press again
    LOG("ch button_1=0|ev button_1 press|due 03 SN|");
    ADV(3, BT, 2, {BLE_P_BUTTON, 0});
    LOG("");
    CMD("devices", NULL, "ok");
    LAST("\"v\":\"press\"");
    tick(999);
    HASNT("due");
    tick(1);
    HAS("due 03 SN|");
    CMD("devices", NULL, "ok");
    LAST("\"p\":\"button\",\"i\":1,\"k\":\"event\",\"v\":null");
    log_[0] = 0;
    // without a number: 2 s of silence make it a new one
    ADV(3, BT, 0xFF, {BLE_P_DIMMER, BLE_EVENT(BLE_EV_LEFT, 3)});
    HAS("ev dimmer_1 rotate_left");
    log_[0] = 0;
    for (int i = 0; i < 5; i++) { now += 1500; ADV(3, BT, 0xFF, {BLE_P_DIMMER, BLE_EVENT(BLE_EV_LEFT, 3)}); }
    LOG("");
    ADV(3, BT, 0xFF, {BLE_P_DIMMER, BLE_EVENT(BLE_EV_LEFT, 4)});
    HAS("ev dimmer_1 rotate_left");
    log_[0] = 0;
    now += 2000;
    ADV(3, BT, 0xFF, {BLE_P_DIMMER, BLE_EVENT(BLE_EV_LEFT, 4)});
    HAS("ev dimmer_1 rotate_left");
    // motion without an "off"
    send(3, BT, 0, 20, 120, V({BLE_P_MOTION, 1}), NULL, NULL);
    tick(60000);
    send(3, BT, 0, 21, 120, V({BLE_P_MOTION, 1}), NULL, NULL); // again: longer
    log_[0] = 0;
    tick(119000);
    HASNT("motion");
    tick(1000);
    HAS("ch motion_1=0|due 03 SN|");
    send(3, BT, 0, 22, 120, V({BLE_P_MOTION, 1}), NULL, NULL);
    send(3, BT, 0, 23, 0, V({BLE_P_MOTION, 1}), NULL, NULL); // this one says "off" itself
    log_[0] = 0;
    tick(130000);
    HASNT("motion");
}

static void t_avail(void)
{
    fresh();
    now = UINT32_MAX - 1000; // the clock starts again in the middle
    CMD("add", "{" M("03") ",\"name\":\"S\"}", "ok");
    CMD("add", "{" M("04") ",\"name\":\"B\"}", "ok");
    CMD("add", "{" M("05") ",\"name\":\"G\"}", "ok");
    ADV(3, BT, 1, {BLE_P_TEMPERATURE, 1});
    ADV(4, IB, 0xFF, {BLE_P_MAJOR, 7});
    HAS("ch major_1=7|ch presence_1=1|due 04 SN|");
    ADV(4, IB, 0xFF, {BLE_P_MAJOR, 7});
    send(5, 0, 0, 0, 0, NULL, 0, NULL, "Tag");
    HAS("ch presence_1=1|due 05 SN|");
    tick(29 * 60000);
    ADV(3, BT, 1, {BLE_P_TEMPERATURE, 1}); // a repeat counts for the presence
    log_[0] = 0;
    tick(60000);
    HAS("due 04 A-|ch presence_1=0|due 04 SN|");
    HASNT("due 03");
    assert(xzg_ble_online() == 1);
    tick(29 * 60000);
    HAS("due 03 A-|");
    log_[0] = 0;
    tick(60 * 60000);
    LOG("");
    ADV(4, IB, 0xFF, {BLE_P_MAJOR, 7});
    LOG("due 04 SNA+|ch presence_1=1|due 04 SN|");
    ADV(3, BT, 2, {BLE_P_TEMPERATURE, 1});
    LOG("due 03 SNA+|");
    ADV(3, IB, 0xFF, {BLE_P_MAJOR, 7}); // a sensor that is a beacon too stays a sensor
    assert(ble_dev_at(0)->fmt == BLE_FMT_BTHOME);
    HASNT("presence");
    // restart: nothing until the first packet or the end of the time, then once
    assert(!ble_store_save());
    boot();
    assert(ble_dev_at(0)->n == 2 && !ble_dev_at(0)->v[0].known && ble_dev_at(1)->fmt == BLE_FMT_IBEACON && !xzg_ble_online());
    tick(29 * 60000);
    LOG("");
    ADV(3, BT, 2, {BLE_P_TEMPERATURE, 1});
    log_[0] = 0;
    tick(60000);
    HAS("due 04 A-|ch presence_1=0|due 04 SN|");
    HAS("due 05 A-|ch presence_1=0|due 05 SN|");
    HASNT("due 03");
    log_[0] = 0;
    tick(60000);
    LOG("");
    cfg.avail_min = 1;
    tick(60000);
    HAS("due 03 A-");
    // the scan is over (no memory): everything goes offline at once and only then
    ADV(3, BT, 3, {BLE_P_TEMPERATURE, 2});
    ADV(4, IB, 0xFF, {BLE_P_MAJOR, 7});
    assert(xzg_ble_online() == 2);
    log_[0] = 0;
    ble_dev_all_offline();
    assert(!xzg_ble_online());
    HAS("due 03 A-");
    HAS("due 04 A-|ch presence_1=0");
    log_[0] = 0;
    tick(120000);
    HASNT("due");
}

static void t_keys(void)
{
    int32_t raw;
    fresh();
    CMD("add", "{" M("03") "}", "ok");
    send(3, BT, 1, 5, 0, V({BLE_P_TEMPERATURE, 1}), NULL, NULL);
    CMD("devices", NULL, "ok");
    LAST("\"enc\":\"need\",\"key\":false");
    CMD("set", "{" M("03") ",\"key\":\"11111111111111111111111111111111\"}", "ok");
    LAST("\"key\":true");
    assert(!strstr(last, "1111"));
    send(3, BT, 1, 5, 0, V({BLE_P_TEMPERATURE, 1}), NULL, NULL); // the number of the unreadable packet was not used up
    assert(xzg_ble_get(A, BLE_P_TEMPERATURE, 1, &raw, NULL) && raw == 1);
    CMD("set", "{" M("03") ",\"key\":\"22222222222222222222222222222222\"}", "ok");
    send(3, BT, 1, 6, 0, V({BLE_P_TEMPERATURE, 2}), NULL, NULL);
    CMD("devices", NULL, "ok");
    LAST("\"enc\":\"bad\",\"key\":true");
    LAST("\"v\":0.01"); // a wrong key deletes nothing
    send(3, BT, 0, 9, 0, NULL, 0, NULL, NULL); // packets without values are not encrypted
    assert(ble_dev_at(0)->enc == BLE_ENC_BAD);
    send(3, BT, 0, 10, 0, V({BLE_P_TEMPERATURE, 7}), NULL, NULL); // open although a key is stored: forged
    assert(xzg_ble_get(A, BLE_P_TEMPERATURE, 1, &raw, NULL) && raw == 1);
    send(3, MI, 0, 10, 0, V({BLE_P_TEMPERATURE, 7}), NULL, NULL);
    send(3, MI, 0, 11, 0, NULL, 0, NULL, NULL); // without values: normal, says nothing about the key
    assert(xzg_ble_get(A, BLE_P_TEMPERATURE, 1, &raw, NULL) && raw == 1 && ble_dev_at(0)->enc == BLE_ENC_BAD);
    send(3, ATC, 0, 11, 0, V({BLE_P_TEMPERATURE, 8}), NULL, NULL); // other formats send both kinds
    assert(xzg_ble_get(A, BLE_P_TEMPERATURE, 1, &raw, NULL) && raw == 8);
    send(3, ATC, 0, 0, 0, V({BLE_P_TEMPERATURE, 9}), NULL, NULL); // new battery: counts from 0
    assert(xzg_ble_get(A, BLE_P_TEMPERATURE, 1, &raw, NULL) && raw == 9);
    assert(strstr(slurp(), "\"key\":\"22222222222222222222222222222222\""));
    CMD("set", "{" M("03") ",\"key\":\"0123456789abcdefABCDEF01\"}", "ok"); // 12 bytes
    assert(strstr(slurp(), "\"key\":\"0123456789abcdefabcdef0100000000\""));
    CMD("set", "{" M("03") ",\"key\":\"\"}", "ok");
    LAST("\"enc\":\"need\",\"key\":false");
    assert(!strstr(slurp(), "\"key\""));
}

static void t_commands(void)
{
    ble_reply_t r;
    char js[1200];
    fresh();
    started = false;
    assert(xzg_ble_command("status", NULL, 0, &r) == ESP_ERR_INVALID_STATE && !r.json);
    started = true;
    CMD("status", NULL, "ok");
    assert(!strcmp(last, "{\"running\":true,\"scanning\":true,\"rate\":0,\"devices\":0,\"online\":0,\"max\":32,\"nearby\":0,\"err\":null}"));
    CMD("a\"b", NULL, "unknownCmd");
    CMD("_export", NULL, "unknownCmd");
    CMD("add", NULL, "badJson");
    CMD("add", "[]", "badJson");
    CMD("add", "{" M("03") "} x", "badJson");
    CMD("add", "{" M("03") "} \n", "ok");
    CMD("add", "{" M("03") "}", "exists");
    CMD("add", "{}", "badMac");
    CMD("add", "{\"mac\":5}", "badMac");
    CMD("add", "{\"mac\":\"A4:C1:38:01:02\"}", "badMac");
    CMD("add", "{\"mac\":\"00:00:00:00:00:00\"}", "badMac");
    CMD("set", "{" M("04") "}", "notFound");
    CMD("delete", "{" M("04") "}", "notFound");
#define BAD(f, want) CMD("set", "{" M("03") "," f "}", want); CMD("add", "{" M("04") "," f "}", want)
    BAD("\"name\":\"\"", "badName");
    BAD("\"name\":\"  \"", "badName");
    BAD("\"name\":null", "badName");
    BAD("\"name\":\"a\\nb\"", "badName");
    BAD("\"name\":\"\xC3\"", "badName");
    BAD("\"name\":\"1234567890123456789012345678901234567890123456789012345678901234\"", "badName");
    BAD("\"key\":\"12\"", "badKey");
    BAD("\"key\":null", "badKey");
    BAD("\"key\":\"1111111111111111111111111111111g\"", "badKey");
    BAD("\"enabled\":1", "badJson");
    BAD("\"body\":{}", "badBody");
    BAD("\"body\":5", "badBody");
    BAD("\"body\":{\"height\":99,\"born\":1985,\"sex\":\"m\"}", "badBody");
    BAD("\"body\":{\"height\":180.5,\"born\":1985,\"sex\":\"m\"}", "badBody");
    BAD("\"body\":{\"height\":180,\"born\":1985,\"sex\":\"x\"}", "badBody");
    assert(ble_dev_count(false) == 1);
    CMD("set", "{" M("03") ",\"name\":\"123456789012345678901234567890123456789012345678901234567890123\"}", "ok");
    CMD("set", "{\"mac\":\"a4:c1:38:01:02:03\",\"name\":\"K\xC3\xBC\\\"che\",\"body\":{\"height\":180,\"born\":1985,\"sex\":\"m\"}}", "ok");
    LAST("\"name\":\"K\xC3\xBC\\\"che\"");
    LAST("\"body\":{\"height\":180,\"born\":1985,\"sex\":\"m\"}");
    int s = saves;
    log_[0] = 0;
    CMD("set", "{" M("03") ",\"enabled\":true}", "ok");
    assert(s == saves); // nothing changed: no write
    LOG("");
    CMD("set", "{" M("03") ",\"body\":null}", "ok");
    assert(!strstr(last, "body"));
    LOG(""); // MQTT does not care
    memset(js, ' ', sizeof(js));
    assert(xzg_ble_command("add", js, 1025, &r) == ESP_OK && !strcmp(r.reason, "tooLong"));
    xzg_ble_reply_free(&r);
    // off and on
    ADV(3, BT, 1, {BLE_P_TEMPERATURE, 1}, {BLE_P_BUTTON, 0});
    log_[0] = 0;
    CMD("set", "{" M("03") ",\"enabled\":false}", "ok");
    LOG("due 03 A-C|");
    LAST("\"online\":false");
    ADV(3, BT, 2, {BLE_P_TEMPERATURE, 2});
    tick(3600000);
    LOG("web|");
    CMD("set", "{" M("03") ",\"enabled\":true}", "ok");
    LOG("due 03 C|");
    ADV(3, BT, 2, {BLE_P_TEMPERATURE, 2});
    LOG("due 03 SNA+|ch temperature_1=2|due 03 S|");
    // full
    for (int i = 1; i < 32; i++)
    {
        snprintf(js, sizeof(js), "{\"mac\":\"A4:C1:38:01:03:%02X\"}", i);
        CMD("add", js, "ok");
    }
    CMD("add", "{" M("04") "}", "full");
}

static void t_scale(void)
{
    int32_t raw;
    fresh();
    CMD("add", "{" M("03") "}", "ok");
    ADV(3, SC, 0xFF, {BLE_P_WEIGHT, 8000}, {BLE_P_IMPEDANCE, 500}, {BLE_P_BODY_FAT, 210});
    log_[0] = 0;
    ADV(3, SC, 0xFF, {BLE_P_WEIGHT, 8000}, {BLE_P_IMPEDANCE, 500});
    LOG("due 03 S|"); // no callback for "unknown"
    assert(!xzg_ble_get(A, BLE_P_BODY_FAT, 1, &raw, NULL) && xzg_ble_get(A, BLE_P_IMPEDANCE, 1, &raw, NULL));
    ADV(3, SC, 0xFF, {BLE_P_WEIGHT, 1200});
    LOG("ch weight_1=1200|due 03 S|");
    assert(!xzg_ble_get(A, BLE_P_IMPEDANCE, 1, &raw, NULL));
}

static void t_store(void)
{
    fresh();
    // failed writes change nothing
    fail_write = 1;
    CMD("add", "{" M("03") "}", "noStorage");
    assert(!ble_dev_at(0) && !slurp());
    CMD("status", NULL, "ok");
    LAST("\"err\":\"noStorage\"");
    fail_write = 0;
    CMD("add", "{" M("03") ",\"name\":\"A\",\"key\":\"11111111111111111111111111111111\"}", "ok");
    CMD("status", NULL, "ok");
    LAST("\"err\":null");
    fail_rename = 1;
    CMD("set", "{" M("03") ",\"name\":\"B\",\"enabled\":false}", "noStorage");
    CMD("delete", "{" M("03") "}", "noStorage");
    assert(ble_dev_find(A) && !strcmp(ble_dev_at(0)->name, "A") && ble_dev_at(0)->enabled && ble_dev_at(0)->has_key);
    fail_rename = 0;
    char tmp[120];
    snprintf(tmp, sizeof(tmp), "%s.tmp", file);
    assert(access(tmp, F_OK)); // no rest
    // a new value: written 5 s later, once
    int s = saves;
    send(3, BT, 1, 1, 0, V({BLE_P_TEMPERATURE, 1}), NULL, NULL);
    tick(4000);
    send(3, BT, 1, 2, 0, V({BLE_P_TEMPERATURE, 1}, {BLE_P_TEMPERATURE, 2}, {BLE_P_BUTTON, 1}), NULL, NULL);
    assert(s == saves);
    tick(1000);
    assert(s + 1 == saves);
    tick(60000);
    assert(s + 1 == saves);
    const char *want = "{\"v\":1,\"disc\":0,\"devices\":[{" M("03") ",\"name\":\"A\",\"fmt\":\"bthome\",\"model\":\"\",\"enabled\":true,\"key\":\"11111111111111111111111111111111\","
                       "\"vals\":[\"temperature\",\"temperature_2\",\"button\"]}]}";
    if (strcmp(slurp(), want)) { printf("got  %s\nwant %s\n", slurp(), want); abort(); }
    ble_store_set_disc(0);
    assert(s + 1 == saves);
    ble_store_set_disc(3);
    assert(s + 2 == saves && strstr(slurp(), "\"disc\":3"));
    // a failed late write is tried again after a minute
    fail_write = 1;
    send(3, BT, 1, 3, 0, V({BLE_P_HUMIDITY, 1}), NULL, NULL);
    tick(5000);
    fail_write = 0;
    tick(59000);
    assert(!strstr(slurp(), "humidity"));
    tick(1000);
    assert(strstr(slurp(), "humidity"));
    // delete while the broker is away, over a restart, without the key
    log_[0] = 0;
    CMD("delete", "{" M("03") "}", "ok");
    LOG("{" M("03") ",\"gone\":true}|");
    assert(!strcmp(last, "{\"ok\":true}") && !strstr(slurp(), "1111") && strstr(slurp(), "\"gone\":true"));
    CMD("devices", NULL, "ok");
    assert(!strcmp(last, "{\"devices\":[]}"));
    assert(!xzg_ble_online() && !xzg_ble_get(A, BLE_P_TEMPERATURE, 1, NULL, NULL));
    boot();
    assert(ble_dev_at(0)->gone && ble_store_disc() == 3);
    tick(100);
    assert(ble_dev_at(0));
    // added again before that: the same entities go on
    CMD("add", "{" M("03") ",\"name\":\"C\"}", "ok");
    assert(ble_dev_at(0)->n == 4 && !ble_dev_at(1) && !ble_dev_at(0)->gone);
    LAST("\"name\":\"C\"");
    CMD("delete", "{" M("03") "}", "ok");
    mqtt_up = true;
    log_[0] = 0;
    tick(100);
    LOG("cleared|");
    assert(!ble_dev_at(0));
    tick(5000);
    assert(!strstr(slurp(), "gone"));
    mqtt_up = false;
    // the marks do not grow for ever
    for (int i = 0; i < 40; i++)
    {
        char js[64];
        snprintf(js, sizeof(js), "{\"mac\":\"A4:C1:38:01:04:%02X\"}", i);
        CMD("add", js, "ok");
        CMD("delete", js, "ok");
    }
    assert(ble_dev_count(true) == 32 && ble_dev_at(0)->mac[5] == 8);
    // damaged file: what can be read; both kinds of discovery are assumed
    spit("{\"devices\":[{" M("03") ",\"name\":\"A\",\"vals\":[\"nonsense\",\"button_2\",\"rssi\",7,\"button_99\",\"uv_index\"]},{\"mac\":\"x\"},{" M("03") ",\"name\":\"B\"},{" M("04") ",\"name\":\"D\"},{");
    boot();
    assert(ble_dev_count(false) == 2 && ble_store_disc() == 3 && ble_dev_at(0)->n == 2 && ble_dev_at(0)->v[0].inst == 2 && ble_dev_at(0)->v[1].prop == BLE_P_UV_INDEX);
    // there but not readable: never overwritten
    unlink(file);
    mkdir(file, 0775);
    boot();
    CMD("add", "{" M("03") "}", "noStorage");
    rmdir(file);
    // no storage wanted
    boot();
    ble_store_load(NULL);
    CMD("add", "{" M("03") "}", "ok");
    assert(!slurp());
    CMD("status", NULL, "ok");
    LAST("\"err\":null");
}

static void t_nearby(void)
{
    fresh();
    ADV(3, BT, 1, {BLE_P_TEMPERATURE, 1});
    CMD("nearby", NULL, "ok");
    assert(!strcmp(last, "{\"left\":120,\"devices\":[]}") && searching);
    ADV(3, BT, 1, {BLE_P_TEMPERATURE, 2140});
    send(3, 0, 0, 0, 0, NULL, 0, NULL, "Out\"side"); // the scan response
    ADV(3, BT, 2, {BLE_P_HUMIDITY, 100});
    send(4, 0, 0, 0, 0, NULL, 0, NULL, NULL); // unknown and without a name
    ADV(5, ATC, 2, {BLE_P_BATTERY, 100});
    now += 2000;
    CMD("nearby", NULL, "ok");
    assert(!strcmp(last, "{\"left\":120,\"devices\":[{" M("03") ",\"name\":\"Out\\\"side\",\"fmt\":\"bthome\",\"model\":\"\",\"enc\":\"none\",\"rssi\":-60,\"age\":2,"
                         "\"vals\":[{\"p\":\"temperature\",\"i\":1,\"k\":\"num\",\"v\":21.4,\"u\":\"°C\"},{\"p\":\"humidity\",\"i\":1,\"k\":\"num\",\"v\":1,\"u\":\"%\"}]},"
                         "{" M("05") ",\"name\":\"\",\"fmt\":\"pvvx\",\"model\":\"LYWSD03MMC\",\"enc\":\"none\",\"rssi\":-60,\"age\":2,\"vals\":[{\"p\":\"battery\",\"i\":1,\"k\":\"num\",\"v\":100,\"u\":\"%\"}]}]}"));
    CMD("add", "{" M("03") "}", "ok");
    LAST("\"name\":\"Out\\\"side\",\"fmt\":\"bthome\"");
    CMD("add", "{" M("05") "}", "ok");
    LAST("\"name\":\"LYWSD03MMC\",\"fmt\":\"pvvx\",\"model\":\"LYWSD03MMC\"");
    CMD("nearby", NULL, "ok");
    LAST("\"devices\":[]");
    // full: the weakest without a format goes first
    for (int i = 0; i < 14; i++) { rssi = -50 - i; send(20 + i, 0, 0, 0, 0, NULL, 0, NULL, "N"); }
    rssi = -90;
    send(50, 0, 0, 0, 0, NULL, 0, NULL, "N"); // the last two places were taken by 03 and 05
    CMD("nearby", NULL, "ok");
    assert(!strstr(last, "02:32"));
    ADV(51, BT, 1, {BLE_P_BATTERY, 1});
    CMD("nearby", NULL, "ok");
    LAST("02:33");
    assert(!strstr(last, "02:21")); // 33 = -63 made room
    LAST("02:20");
    rssi = -60;
    // left alone it ends after 120 s
    CMD("status", NULL, "ok");
    LAST("\"nearby\":120");
    tick(60000);
    CMD("status", NULL, "ok");
    LAST("\"nearby\":60");
    CMD("nearby", NULL, "ok");
    tick(60000);
    CMD("nearby", NULL, "ok"); // still open, but the devices were not heard for 120 s
    LAST("\"devices\":[]");
    assert(searching);
    tick(120000);
    assert(!searching && !ble_nearby_on());
    CMD("status", NULL, "ok");
    LAST("\"nearby\":0");
    n_status = 0;
    for (int i = 0; i < 100; i++) { ble_adv_count += i % 2 ? 300 : 100; tick(1000); }
    assert(n_status >= 1 && n_status <= 20);
}

static void t_backup(void)
{
    fresh();
    assert(!xzg_ble_export(root));
    CMD("add", "{" M("03") ",\"name\":\"A\",\"key\":\"11111111111111111111111111111111\"}", "ok");
    CMD("add", "{" M("04") ",\"name\":\"B\",\"body\":{\"height\":170,\"born\":1990,\"sex\":\"f\"}}", "ok");
    send(3, BT, 1, 1, 0, V({BLE_P_TEMPERATURE, 2140}), NULL, NULL);
    ble_store_set_disc(1);
    char *x = xzg_ble_export(root);
    assert(x && strstr(x, "1111111111") && !strstr(x, "disc") && !strstr(x, "gone"));
    // running: other devices, the known one keeps its value
    CMD("delete", "{" M("04") "}", "ok");
    CMD("add", "{" M("05") "}", "ok");
    CMD("set", "{" M("03") ",\"name\":\"Z\"}", "ok");
    log_[0] = 0;
    assert(xzg_ble_import(root, x) == ESP_OK);
    assert(!strcmp(ble_dev_find(A)->name, "A") && xzg_ble_get(A, BLE_P_TEMPERATURE, 1, NULL, NULL) && xzg_ble_online() == 1);
    assert(ble_dev_count(false) == 2 && ble_dev_count(true) == 1);
    LOG("due 03 A+C|due 04 C|{" M("05") ",\"gone\":true}|");
    char *y = xzg_ble_export(root);
    assert(!strcmp(x, y));
    free(y);
    // nothing changes when something is wrong
    char *before = strdup(slurp());
    static const char *const BADS[] = {"", "5", "[]", "{}", "{\"v\":2,\"devices\":[]}", "{\"v\":1,\"devices\":[]} x", "{\"v\":1,\"devices\":{}}", "{\"v\":1,\"devices\":[{}]}",
        "{\"v\":1,\"devices\":[{" M("06") "}]}", "{\"v\":1,\"devices\":[{" M("06") ",\"name\":\"a\"},{" M("06") ",\"name\":\"b\"}]}",
        "{\"v\":1,\"devices\":[{" M("06") ",\"name\":\"a\",\"key\":\"1\"}]}", "{\"v\":1,\"devices\":[{" M("06") ",\"name\":\"a\",\"gone\":true}]}",
        "{\"v\":1,\"devices\":[{" M("06") ",\"name\":\"a\"}]", "{\"v\":1,\"devices\":[{" M("06") ",\"name\":\"a\"},]}"};
    for (int i = 0; i < sizeof(BADS) / sizeof(*BADS); i++) assert(xzg_ble_import(root, BADS[i]) == ESP_ERR_INVALID_ARG);
    char big[4096] = "{\"v\":1,\"devices\":[";
    for (int i = 0; i < 33; i++) sprintf(big + strlen(big), "%s{\"mac\":\"A4:C1:38:01:05:%02X\",\"name\":\"n\"}", i ? "," : "", i);
    strcat(big, "]}");
    assert(xzg_ble_import(root, big) == ESP_ERR_INVALID_ARG);
    fail_write = 1;
    assert(xzg_ble_import(root, NULL) == ESP_FAIL && ble_dev_count(false) == 2);
    fail_write = 0;
    assert(!strcmp(before, slurp()));
    free(before);
    // written differently, as a JSON library does
    cJSON *j = cJSON_Parse(x);
    y = cJSON_Print(j);
    cJSON_Delete(j);
    drop(); // the parser does not run
    assert(xzg_ble_import(root, NULL) == ESP_OK && !ble_dev_at(0));
    assert(!xzg_ble_export(root) && strstr(slurp(), "\"gone\":true") && strstr(slurp(), "\"disc\":1") && !strstr(slurp(), "1111"));
    assert(xzg_ble_import(root, y) == ESP_OK && !ble_dev_at(0));
    free(y);
    y = xzg_ble_export(root);
    assert(!strcmp(x, y) && !ble_dev_at(0));
    free(y);
    // the host runs without the parser: its devices become offline, the deleted one is not touched, nothing is written
    y = strdup(slurp());
    const bool up = mqtt_up;
    mqtt_up = true;
    log_[0] = 0;
    assert(ble_mqtt_offline(root) && !ble_dev_at(0));
    LOG("off 03|off 04|");
    mqtt_up = false;
    assert(!ble_mqtt_offline(root) && !ble_dev_at(0));
    mqtt_up = up;
    assert(ble_mqtt_offline("/nonexistent/ble") && !strcmp(y, slurp()));
    free(y);
    boot();
    assert(ble_dev_count(false) == 2 && ble_dev_count(true) == 1 && ble_store_disc() == 1);
    assert(!ble_mqtt_offline(root) && ble_dev_count(false) == 2); // it runs: they are its own
    unlink(file);
    drop();
    assert(xzg_ble_import(root, x) == ESP_OK && slurp() && !strstr(slurp(), "gone"));
    free(x);
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    assert(mkdtemp(dir));
    snprintf(root, sizeof(root), "%s/ble", dir);
    snprintf(file, sizeof(file), "%s/devices.json", root);
    t_values();
    t_events();
    t_avail();
    t_keys();
    t_commands();
    t_scale();
    t_store();
    t_nearby();
    t_backup();
    drop();
    unlink(file);
    rmdir(root);
    rmdir(dir);
    puts("core: ok");
}
