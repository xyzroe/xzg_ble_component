// Decodes lines "address key|- advertisement" with the decoders of the component, one JSON line each. Built by adv.py
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ble_int.h"

uint32_t ble_now_ms(void) { return 0; }
static size_t hex(const char *s, uint8_t *b, size_t cap)
{
    size_t n = 0;
    unsigned v;
    for (; *s && n < cap; s++)
        if (*s != ':' && sscanf(s, "%2x", &v) == 1) { b[n++] = v; s++; }
    return n;
}
int main(void)
{
    char mac[32], key[40], adv[128];
    while (scanf("%31s %39s %127s", mac, key, adv) == 3)
    {
        uint8_t k[16] = {0}, d[62];
        const ble_body_t body = {.height = 180, .male = 1, .born = 1986};
        ble_in_t in = {.rssi = -60, .body = &body, .year = 2026};
        ble_decoded_t r;
        ble_out_t o = {0};
        hex(mac, in.mac, 6);
        if (*key != '-') { hex(key, k, 16); in.key = k; }
        const size_t n = hex(adv, d, sizeof(d));
        ble_decode(d, n, &in, &r);
        ble_out_fmt(&o, "{\"fmt\":\"%s\",\"enc\":%u,\"counter\":%d,\"model\":\"%s\",\"vals\":{", ble_fmt_name(r.fmt), r.enc, (int)r.counter, r.model ? r.model : "");
        for (int i = 0; i < r.n; i++)
        {
            ble_out_raw(&o, i ? "," : "");
            ble_out_key(&o, r.v[i].prop, r.v[i].inst);
            ble_out_raw(&o, ":");
            ble_out_value(&o, r.v[i].prop, r.v[i].raw, r.text);
        }
        ble_out_raw(&o, "}}");
        puts(o.p);
        free(o.p);
    }
}
