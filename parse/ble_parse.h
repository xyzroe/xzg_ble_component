#pragma once
// Decoders: pure C, no IDF calls (host_test). One advertisement in, values out.
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "ble_props.h"

#define BLE_VALUES_MAX 16
#define BLE_TEXT_BYTES 48 // = xzg_ble.h
#define BLE_KEY_BYTES 16

// Name = "fmt" in JSON and devices.json
#define BLE_FMTS(X) \
    X(GENERIC, "generic") X(BTHOME, "bthome") X(BTHOME1, "bthome1") X(MIBEACON, "mibeacon") X(ATC, "atc") X(PVVX, "pvvx") \
    X(SCALE, "scale") X(SCALE2, "scale2") X(IBEACON, "ibeacon") X(EDDYSTONE, "eddystone") X(ITAG, "itag") X(STD, "std") X(ESPRUINO, "espruino")
typedef enum {
#define X(id, ...) BLE_FMT_##id,
    BLE_FMTS(X)
#undef X
    BLE_FMT_COUNT_
} ble_fmt_t; // GENERIC = nothing decoded, only presence
const char *ble_fmt_name(uint8_t fmt);
uint8_t ble_fmt_find(const char *name);  // GENERIC when unknown
bool ble_fmt_presence(uint8_t fmt);      // GENERIC, IBEACON, EDDYSTONE, ITAG: gets the value "presence" from the core, never offline

typedef enum { BLE_ENC_NONE, BLE_ENC_NEED, BLE_ENC_BAD, BLE_ENC_OK } ble_enc_t; // not encrypted, no key, wrong key, decrypted

typedef struct { uint8_t prop, inst; int32_t raw; } ble_val_t;

typedef struct { uint8_t height; uint8_t male; uint16_t born; } ble_body_t; // cm, 0 / 1, year; height 0 = not set

typedef struct {
    uint8_t mac[6];          // as printed, first byte = OUI
    int8_t rssi;
    const uint8_t *key;      // 16 bytes (MiBeacon v2/v3: the first 12), NULL = none
    const ble_body_t *body;  // NULL = none
    uint16_t year;           // now, 0 = the clock is not set
} ble_in_t;

typedef struct {
    uint8_t fmt, enc;        // ble_fmt_t, ble_enc_t
    uint8_t n;
    ble_val_t v[BLE_VALUES_MAX];
    int32_t counter;         // packet id / frame counter, -1 = none: same as before = repeat, dropped by the core
    uint16_t off_s;          // the BLE_P_MOTION of this packet has no "off": the core clears it after this time; 0 = has one
    const char *model;       // flash, or NULL
    char text[BLE_TEXT_BYTES]; // of the BLE_K_TEXT value
    char name[32];           // name in the advertisement, "" = none
} ble_decoded_t;

// data = AD structures. false = nothing known in it (out->name may be set, fmt = GENERIC). true with n = 0: format known, no value
// (no key, or a scale that is still measuring). Finished: calls the decoders below.
bool ble_decode(const uint8_t *data, size_t len, const ble_in_t *in, ble_decoded_t *out);

// For the decoders. A second value of the same property gets inst 2, 3, ... false = full
bool ble_put(ble_decoded_t *out, uint8_t prop, int32_t raw);
bool ble_put_text(ble_decoded_t *out, uint8_t prop, const char *s, size_t n); // false = there is a text already or it is not valid UTF-8
static inline uint16_t ble_u16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static inline uint32_t ble_u24(const uint8_t *p) { return ble_u16(p) | (uint32_t)p[2] << 16; }
static inline uint32_t ble_u32(const uint8_t *p) { return ble_u24(p) | (uint32_t)p[3] << 24; }

// One decoder per format: p[n] = service data after the UUID, or manufacturer data after the company id. true = it was this format:
// fmt, enc, counter, model, values are set. Must accept any bytes of any length.
typedef bool (*ble_decoder_t)(const uint8_t *p, size_t n, const ble_in_t *in, ble_decoded_t *out);
bool ble_dec_bthome(const uint8_t *p, size_t n, const ble_in_t *in, ble_decoded_t *out);      // FCD2 (v2)
bool ble_dec_bthome1(const uint8_t *p, size_t n, const ble_in_t *in, ble_decoded_t *out);     // 181C
bool ble_dec_bthome1_enc(const uint8_t *p, size_t n, const ble_in_t *in, ble_decoded_t *out); // 181E
bool ble_dec_mibeacon(const uint8_t *p, size_t n, const ble_in_t *in, ble_decoded_t *out);    // FE95
bool ble_dec_atc(const uint8_t *p, size_t n, const ble_in_t *in, ble_decoded_t *out);         // 181A: ATC1441 and pvvx, by length
bool ble_dec_scale(const uint8_t *p, size_t n, const ble_in_t *in, ble_decoded_t *out);       // 181D
bool ble_dec_scale2(const uint8_t *p, size_t n, const ble_in_t *in, ble_decoded_t *out);      // 181B, with body fat
bool ble_dec_eddystone(const uint8_t *p, size_t n, const ble_in_t *in, ble_decoded_t *out);   // FEAA
bool ble_dec_ibeacon(const uint8_t *p, size_t n, const ble_in_t *in, ble_decoded_t *out);     // company 004C
bool ble_dec_espruino(const uint8_t *p, size_t n, const ble_in_t *in, ble_decoded_t *out);    // company 0590
bool ble_dec_std_temp(const uint8_t *p, size_t n, const ble_in_t *in, ble_decoded_t *out);    // 2A6E
bool ble_dec_std_hum(const uint8_t *p, size_t n, const ble_in_t *in, ble_decoded_t *out);     // 2A6F
bool ble_dec_std_batt(const uint8_t *p, size_t n, const ble_in_t *in, ble_decoded_t *out);    // 180F, 2A19

// AES-CCM with a 4 byte tag. aad may be NULL. false = wrong tag. tag NULL = not checked (only the old MiBeacon v2/v3 needs that). In IDF: PSA, in host_test: OpenSSL (BLE_CCM_OPENSSL)
bool ble_ccm_decrypt(const uint8_t key[BLE_KEY_BYTES], const uint8_t *nonce, size_t nonce_len, const uint8_t *aad, size_t aad_len,
                     const uint8_t *in, size_t len, const uint8_t tag[4], uint8_t *out);
