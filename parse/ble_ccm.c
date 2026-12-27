// AES-CCM: PSA in IDF, OpenSSL in host_test. Stub: task P2
#include "ble_parse.h"
bool ble_ccm_decrypt(const uint8_t key[BLE_KEY_BYTES], const uint8_t *nonce, size_t nonce_len, const uint8_t *aad, size_t aad_len,
                     const uint8_t *in, size_t len, const uint8_t tag[4], uint8_t *out) { return false; }
