// AES-CCM with a 4 byte tag
#include "parse_test.h"
static void vec(const char *key, const char *nonce, const char *aad, const char *text, const char *tag, const char *want)
{
    uint8_t k[16], n[13], a[32], c[64], t[4], w[64], o[64] = {0};
    hex(key, k, 16);
    const size_t nl = hex(nonce, n, 13), al = hex(aad, a, 32), cl = hex(text, c, 64);
    hex(tag, t, 4);
    hex(want, w, 64);
    t_count += 4;
    t_fail += !(ble_ccm_decrypt(k, n, nl, al ? a : NULL, al, c, cl, t, o) && !memcmp(o, w, cl));
    memset(o, 0, sizeof(o));
    t_fail += !(ble_ccm_decrypt(k, n, nl, al ? a : NULL, al, c, cl, NULL, o) && !memcmp(o, w, cl)); // tag not checked
    t[3] ^= 1;
    t_fail += ble_ccm_decrypt(k, n, nl, al ? a : NULL, al, c, cl, t, o);
    t[3] ^= 1;
    k[0] ^= 1;
    t_fail += ble_ccm_decrypt(k, n, nl, al ? a : NULL, al, c, cl, t, o);
}
int main(void)
{
    // NIST SP 800-38C, example 1 (public domain)
    vec("404142434445464748494a4b4c4d4e4f", "10111213141516", "0001020304050607", "7162015b", "4dac255d", "20212223");
    // bthome.io/encryption, the example of the format description
    vec("231d39c1d7cc1ab1aee224cd096db932", "5448e68f80a5d2fc4133221100", "", "e445f3c9962b", "6c7c4519", "02ca0903bf13");
    uint8_t b[65] = {0}, k[16] = {0};
    t_count += 2;
    t_fail += ble_ccm_decrypt(k, b, 12, NULL, 0, b, 0, b, b) + ble_ccm_decrypt(k, b, 12, NULL, 0, b, 65, b, b);
    return done("ccm");
}
