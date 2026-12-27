#pragma once
// Helpers of the test_parse_*.c files: advertisement as hex in, state-like JSON out
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ble_int.h"

uint32_t ble_now_ms(void) { return 0; }
static int t_fail, t_count;

static size_t hex(const char *s, uint8_t *b, size_t cap)
{
    size_t n = 0;
    unsigned v;
    for (; *s; s++)
    {
        if (*s == ' ' || *s == ':') continue;
        assert(n < cap && sscanf(s, "%2x", &v) == 1);
        b[n++] = v;
        s++;
    }
    return n;
}

// "fmt enc {values}" of the advertisement (AD structures as hex) against what is expected
static void check_in(int line, const char *adv, ble_in_t in, const char *want)
{
    uint8_t *b = malloc(64); // exact size below: the address sanitizer sees a read behind the end
    const size_t n = hex(adv, b, 64);
    uint8_t *d = malloc(n ? n : 1);
    memcpy(d, b, n);
    ble_decoded_t r;
    ble_out_t o = {0};
    const bool known = ble_decode(d, n, &in, &r);
    ble_out_fmt(&o, "%s %u {", known ? ble_fmt_name(r.fmt) : "-", r.enc);
    for (int i = 0; i < r.n; i++)
    {
        ble_out_raw(&o, i ? "," : "");
        ble_out_key(&o, r.v[i].prop, r.v[i].inst);
        ble_out_raw(&o, ":");
        ble_out_value(&o, r.v[i].prop, r.v[i].raw, r.text);
    }
    ble_out_raw(&o, "}");
    t_count++;
    if (strcmp(o.p, want))
    {
        t_fail++;
        printf("line %d\n  got  %s\n  want %s\n", line, o.p, want);
    }
    for (size_t k = 0; k < n; k++) // cut at every length: must not read behind the end
    {
        uint8_t *c = malloc(k ? k : 1);
        memcpy(c, d, k);
        ble_decode(c, k, &in, &r);
        free(c);
    }
    free(o.p);
    free(d);
    free(b);
}
#define CHECK(adv, want) check_in(__LINE__, adv, (ble_in_t){.mac = {0xA4, 0xC1, 0x38, 1, 2, 3}, .rssi = -60, .year = 2026}, want)
#define CHECK_IN(adv, in, want) check_in(__LINE__, adv, in, want)
static int done(const char *name) { printf("%s: %d checks, %d failed\n", name, t_count, t_fail); return t_fail != 0; }
