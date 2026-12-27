// AES-CCM: PSA in IDF, OpenSSL in host_test
#include <string.h>
#include "ble_parse.h"

#define MAX_TEXT 64 // an extended advertisement is not decoded, a legacy one has 31 bytes
#define TAG 4

// Without a tag the text is ENcrypted once more: CCM is a counter mode, that gives the plain text, and no other algorithm is needed
#ifdef BLE_CCM_OPENSSL
#include <openssl/evp.h>
static bool ccm(const uint8_t *key, const uint8_t *nonce, size_t nl, const uint8_t *aad, size_t al, const uint8_t *in, size_t len, const uint8_t *tag, uint8_t *out)
{
    EVP_CIPHER_CTX *c = EVP_CIPHER_CTX_new();
    const int enc = !tag;
    int l;
    const bool ok = c && EVP_CipherInit_ex(c, EVP_aes_128_ccm(), NULL, NULL, NULL, enc) == 1 &&
                    EVP_CIPHER_CTX_ctrl(c, EVP_CTRL_CCM_SET_IVLEN, (int)nl, NULL) == 1 &&
                    EVP_CIPHER_CTX_ctrl(c, EVP_CTRL_CCM_SET_TAG, TAG, (void *)tag) == 1 &&
                    EVP_CipherInit_ex(c, NULL, NULL, key, nonce, enc) == 1 &&
                    EVP_CipherUpdate(c, NULL, &l, NULL, (int)len) == 1 &&
                    (!al || EVP_CipherUpdate(c, NULL, &l, aad, (int)al) == 1) &&
                    EVP_CipherUpdate(c, out, &l, in, (int)len) == 1;
    EVP_CIPHER_CTX_free(c);
    return ok;
}
#else
#include "psa/crypto.h"
static bool ccm(const uint8_t *key, const uint8_t *nonce, size_t nl, const uint8_t *aad, size_t al, const uint8_t *in, size_t len, const uint8_t *tag, uint8_t *out)
{
    const psa_algorithm_t alg = PSA_ALG_AEAD_WITH_SHORTENED_TAG(PSA_ALG_CCM, TAG);
    psa_key_attributes_t a = PSA_KEY_ATTRIBUTES_INIT;
    psa_key_id_t id;
    size_t l;
    uint8_t b[MAX_TEXT + TAG]; // PSA wants text and tag in one piece
    psa_set_key_type(&a, PSA_KEY_TYPE_AES);
    psa_set_key_bits(&a, BLE_KEY_BYTES * 8);
    psa_set_key_usage_flags(&a, tag ? PSA_KEY_USAGE_DECRYPT : PSA_KEY_USAGE_ENCRYPT);
    psa_set_key_algorithm(&a, alg);
    if (psa_crypto_init() != PSA_SUCCESS || psa_import_key(&a, key, BLE_KEY_BYTES, &id) != PSA_SUCCESS) return false;
    psa_status_t s;
    if (tag)
    {
        memcpy(b, in, len);
        memcpy(b + len, tag, TAG);
        s = psa_aead_decrypt(id, alg, nonce, nl, aad, al, b, len + TAG, out, len, &l);
    }
    else if ((s = psa_aead_encrypt(id, alg, nonce, nl, aad, al, in, len, b, sizeof(b), &l)) == PSA_SUCCESS) memcpy(out, b, len);
    psa_destroy_key(id);
    return s == PSA_SUCCESS;
}
#endif

bool ble_ccm_decrypt(const uint8_t key[BLE_KEY_BYTES], const uint8_t *nonce, size_t nonce_len, const uint8_t *aad, size_t aad_len,
                     const uint8_t *in, size_t len, const uint8_t tag[4], uint8_t *out)
{
    if (!key || !len || len > MAX_TEXT || nonce_len < 7 || nonce_len > 13) return false;
    return ccm(key, nonce, nonce_len, aad, aad ? aad_len : 0, in, len, tag, out);
}
