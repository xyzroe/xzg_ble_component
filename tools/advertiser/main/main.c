// BLE test advertiser: sends the packets of table.h (made by devices.py) one after the other, each device with its own address.
// Commands on the serial port: README.md
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "driver/uart.h"
#include "esp_log.h"
#include "esp_random.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "host/ble_hs.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "nvs_flash.h"
#include "psa/crypto.h"

enum { T_UINT, T_INT, T_FLOAT };
enum { E_NONE, E_BTHOME, E_BTHOME1, E_MI5, E_MI3, E_ATC }; // order of ENC in devices.py
typedef struct { const char *key; uint8_t off, size, be, type; double mul; int add; } field_t; // raw = value * mul + add
typedef struct
{
    const char *event;                       // NULL = sent all the time
    uint8_t enc, len, total, p0, pt, cnt;    // length without / with counter and tag; start of the service data, of the text; counter byte, 0 = none
    uint8_t nf;
    const field_t *f;
    uint8_t d[31];
} frame_t;
typedef struct { const char *name; uint8_t mac[6], key[16], n; frame_t *f; } device_t;
#include "table.h"

#define DEVS (int)(sizeof(DEV) / sizeof(DEV[0]))
#define ITVL BLE_GAP_ADV_ITVL_MS(20)
#define PORT UART_NUM_0

static uint32_t s_cnt[DEVS];
static bool s_on[DEVS], s_paused;
static int s_dwell = 120, s_burst = 1000;
static volatile bool s_sync;
static struct { const frame_t *f; int dev; } s_press;

// Text at in[n] -> the same place, tag behind it
static bool ccm(const uint8_t *key, const uint8_t *nonce, size_t nl, bool aad, uint8_t *in, size_t n, uint8_t tag[4])
{
    const psa_algorithm_t alg = PSA_ALG_AEAD_WITH_SHORTENED_TAG(PSA_ALG_CCM, 4);
    psa_key_attributes_t a = PSA_KEY_ATTRIBUTES_INIT;
    psa_key_id_t id;
    uint8_t b[40];
    size_t l;
    psa_set_key_type(&a, PSA_KEY_TYPE_AES);
    psa_set_key_bits(&a, 128);
    psa_set_key_usage_flags(&a, PSA_KEY_USAGE_ENCRYPT);
    psa_set_key_algorithm(&a, alg);
    if (psa_import_key(&a, key, 16, &id) != PSA_SUCCESS) return false;
    const psa_status_t s = psa_aead_encrypt(id, alg, nonce, nl, (const uint8_t *)"\x11", aad, in, n, b, sizeof(b), &l);
    psa_destroy_key(id);
    if (s != PSA_SUCCESS) return false;
    memcpy(in, b, n);
    memcpy(tag, b + n, 4);
    return true;
}

static bool build(const device_t *v, const frame_t *f, uint32_t cnt, uint8_t out[31])
{
    uint8_t rev[6], nonce[13], key[16], tag[4], c[4] = {cnt, cnt >> 8, cnt >> 16, cnt >> 24};
    uint8_t *p = out + f->p0, *text = out + f->pt, *tail = out + f->len;
    const size_t n = f->len - f->pt;
    for (int i = 0; i < 6; i++) rev[i] = v->mac[5 - i];
    memcpy(key, v->key, 16);
    memcpy(out, f->d, f->len);
    if (f->cnt) out[f->cnt] = cnt;
    switch (f->enc)
    {
    case E_BTHOME: // address, UUID, device info, counter
    case E_BTHOME1: // without the device info
    {
        const bool v1 = f->enc == E_BTHOME1;
        memcpy(nonce, v->mac, 6);
        memcpy(nonce + 6, p - 2, 3);
        memcpy(nonce + 9 - v1, c, 4);
        memcpy(tail, c, 4);
        return ccm(key, nonce, 13 - v1, v1, text, n, tail + 4);
    }
    case E_MI5: // address, product id, frame counter, 3 bytes of the counter
        memcpy(nonce, rev, 6);
        memcpy(nonce + 6, p + 2, 3);
        memcpy(nonce + 9, c + 1, 3);
        memcpy(tail, c + 1, 3);
        return ccm(key, nonce, 12, true, text, n, tail + 3);
    case E_MI3: // key of 12 bytes, one byte instead of a tag
        memcpy(key + 6, "\x8d\x3d\x3c\x97", 4);
        memcpy(key + 10, v->key + 6, 6);
        memcpy(nonce, p, 5);
        memcpy(nonce + 5, c + 1, 3);
        memcpy(nonce + 8, rev, 5);
        memcpy(tail, c + 1, 3);
        if (!ccm(key, nonce, 13, true, text, n, tag)) return false;
        tail[3] = tag[0];
        return true;
    case E_ATC: // address, head of the AD structure, counter
        memcpy(nonce, rev, 6);
        memcpy(nonce + 6, p - 4, 5);
        return ccm(key, nonce, 11, true, text, n, tail);
    }
    return true;
}

static void send(int i, const frame_t *f, int ms)
{
    static int last;
    const device_t *v = &DEV[i];
    const struct ble_gap_adv_params par = {.conn_mode = BLE_GAP_CONN_MODE_NON, .disc_mode = BLE_GAP_DISC_MODE_GEN, .itvl_min = ITVL, .itvl_max = ITVL + 8};
    uint8_t d[31], rsp[31], rev[6];
    const size_t n = strlen(v->name);
    for (int k = 0; k < 6; k++) rev[k] = v->mac[5 - k];
    rsp[0] = n + 1;
    rsp[1] = 0x09;
    memcpy(rsp + 2, v->name, n);
    int e = build(v, f, ++s_cnt[i], d) ? ble_hs_id_set_rnd(rev) : -1;
    if (!e) e = ble_gap_adv_set_data(d, f->total);
    if (!e) e = ble_gap_adv_rsp_set_data(rsp, n + 2);
    if (!e) e = ble_gap_adv_start(BLE_OWN_ADDR_RANDOM, NULL, BLE_HS_FOREVER, &par, NULL, NULL);
    if (e && e != last) printf("# device %d: error %d\n", i + 1, e);
    last = e;
    vTaskDelay(pdMS_TO_TICKS(ms));
    if (!e) ble_gap_adv_stop();
}

// ---- commands
static bool number(const char *s, double *v)
{
    char *e;
    if (!s) return false;
    if (!strcmp(s, "true") || !strcmp(s, "false"))
    {
        *v = *s == 't';
        return true;
    }
    *v = strtod(s, &e);
    return e != s && !*e && isfinite(*v);
}

static bool selection(const char *s, bool *on) // all, or 1,4-6
{
    memset(on, 0, DEVS);
    if (!s) return false;
    if (!strcmp(s, "all")) { memset(on, 1, DEVS); return true; }
    while (*s)
    {
        char *e;
        long a = strtol(s, &e, 10), b = a;
        if (e == s) return false;
        if (*e == '-') { s = e + 1; b = strtol(s, &e, 10); if (e == s) return false; }
        if (a < 1 || b < a || b > DEVS || (*e && *e != ',')) return false;
        for (; a <= b; a++) on[a - 1] = true;
        s = *e ? e + 1 : e;
    }
    return true;
}

static const char *set(int i, const char *key, const char *val)
{
    const char *err = "no such value";
    double x;
    if (!key || !number(val, &x)) return "number expected";
    for (int pass = 0; pass < 2; pass++) // check all packets, then write
        for (int k = 0; k < DEV[i].n; k++)
            for (int j = 0; j < DEV[i].f[k].nf; j++)
            {
                const field_t *f = &DEV[i].f[k].f[j];
                uint8_t *d = DEV[i].f[k].d + f->off;
                if (strcmp(f->key, key)) continue;
                const double r = round(x * f->mul + f->add), top = ldexp(1, 8 * f->size - (f->type == T_INT));
                if (f->type != T_FLOAT && (r >= top || r < (f->type == T_INT ? -top : 0))) return "out of range";
                err = NULL;
                if (!pass) continue;
                const float fl = x * f->mul;
                uint32_t raw = (uint32_t)(int64_t)r;
                if (f->type == T_FLOAT) memcpy(&raw, &fl, 4);
                for (int b = 0; b < f->size; b++) d[f->be ? f->size - 1 - b : b] = raw >> 8 * b;
            }
    return err;
}

static const char *command(char *line)
{
    char *save, *cmd = strtok_r(line, " ", &save), *a = strtok_r(NULL, " ", &save), *b = strtok_r(NULL, " ", &save), *c = strtok_r(NULL, " ", &save);
    bool sel[DEVS];
    const int i = a ? atoi(a) - 1 : -1;
    const bool dev = i >= 0 && i < DEVS;
    if (!cmd) return NULL;
    if (!strcmp(cmd, "help"))
        puts("list | dump [SEL] | only SEL | pause | resume | press N [EVENT] | set N VALUE NUMBER | dwell MS | burst MS\nSEL: all or 1,4-6");
    else if (!strcmp(cmd, "list"))
    {
        for (int k = 0; k < DEVS; k++)
        {
            printf("%d %s \"%s\"", k + 1, s_on[k] ? "on" : "off", DEV[k].name);
            for (int j = 0; j < DEV[k].n; j++)
                if (DEV[k].f[j].event) printf(" %s", DEV[k].f[j].event);
            puts("");
        }
        printf("%s, dwell %d ms, burst %d ms\n", s_paused ? "paused" : "sending", s_dwell, s_burst);
    }
    else if (!strcmp(cmd, "dump")) // address, packet, event, advertisement
    {
        if (!selection(a ? a : "all", sel)) return "bad selection";
        for (int k = 0; k < DEVS; k++)
            for (int j = 0; sel[k] && j < DEV[k].n; j++)
            {
                const uint8_t *m = DEV[k].mac;
                uint8_t d[31];
                if (!build(&DEV[k], &DEV[k].f[j], ++s_cnt[k], d)) return "encryption";
                printf("@ %02X:%02X:%02X:%02X:%02X:%02X %d ", m[0], m[1], m[2], m[3], m[4], m[5], j);
                for (int x = 0; x < DEV[k].f[j].total; x++) printf("%02x", d[x]);
                puts("");
            }
    }
    else if (!strcmp(cmd, "only"))
    {
        if (!selection(a, sel)) return "bad selection";
        memcpy(s_on, sel, sizeof(sel));
    }
    else if (!strcmp(cmd, "pause")) s_paused = true;
    else if (!strcmp(cmd, "resume")) s_paused = false;
    else if (!strcmp(cmd, "press"))
    {
        if (!dev) return "no such device";
        for (int k = 0; k < DEV[i].n; k++)
        {
            const frame_t *f = &DEV[i].f[k];
            if (!f->event || (b && strcmp(b, f->event))) continue;
            s_press.f = f;
            s_press.dev = i;
            return NULL;
        }
        return "no such event";
    }
    else if (!strcmp(cmd, "set")) return dev ? set(i, b, c) : "no such device";
    else if (!strcmp(cmd, "dwell") || !strcmp(cmd, "burst"))
    {
        const int ms = a ? atoi(a) : 0;
        if (ms < 30 || ms > 60000) return "30-60000";
        *(*cmd == 'd' ? &s_dwell : &s_burst) = ms;
    }
    else return "unknown command, try help";
    return NULL;
}

static void console(void)
{
    static char line[96];
    static size_t n;
    char c;
    while (uart_read_bytes(PORT, &c, 1, 0) == 1)
    {
        if (c != '\r' && c != '\n')
        {
            if (n < sizeof(line) - 1) line[n++] = c;
            continue;
        }
        if (!n) continue;
        line[n] = 0;
        n = 0;
        const char *e = command(line);
        printf(e ? "ERR %s\n" : "OK\n", e);
    }
}

static void on_sync(void) { s_sync = true; }
static void host(void *arg)
{
    nimble_port_run();
    nimble_port_freertos_deinit();
}

void app_main(void)
{
    if (nvs_flash_init() != ESP_OK) // left over from another firmware
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ESP_ERROR_CHECK(nvs_flash_init());
    }
    ESP_ERROR_CHECK(uart_driver_install(PORT, 512, 0, 0, NULL, 0));
    ESP_ERROR_CHECK(psa_crypto_init() == PSA_SUCCESS ? ESP_OK : ESP_FAIL);
    ESP_ERROR_CHECK(nimble_port_init());
    ble_hs_cfg.sync_cb = on_sync;
    nimble_port_freertos_init(host);
    while (!s_sync) vTaskDelay(1);
    memset(s_on, 1, sizeof(s_on));
    for (int i = 0; i < DEVS; i++) s_cnt[i] = esp_random() & 0xFFFFFF; // a restart must not look like a repeat
    printf("BLE advertiser: %d devices, try help\n", DEVS);
    for (int i = 0, k = 0;;) // one packet per turn
    {
        console();
        if (s_press.f)
        {
            const frame_t *f = s_press.f;
            s_press.f = NULL;
            send(s_press.dev, f, s_burst); // one counter value: one event
            continue;
        }
        if (k >= DEV[i].n)
        {
            k = 0;
            i = (i + 1) % DEVS;
            if (!i) vTaskDelay(1); // nothing may be on
        }
        const frame_t *f = &DEV[i].f[k++];
        if (s_paused) vTaskDelay(pdMS_TO_TICKS(20));
        else if (s_on[i] && !f->event) send(i, f, s_dwell);
    }
}
