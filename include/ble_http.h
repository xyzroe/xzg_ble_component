#pragma once
// REST API /api/ble/*. Contract: docs/BLE_INTERFACES.md
#include "esp_err.h"
#include "esp_http_server.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    esp_err_t (*register_uri)(httpd_handle_t server, const httpd_uri_t *uri); // login + IP check; NULL = httpd_register_uri_handler
} ble_http_hooks_t;

// Registers two wildcard handlers, GET and POST /api/ble/* : the server needs uri_match_fn = httpd_uri_match_wildcard.
esp_err_t ble_http_register(httpd_handle_t server, const ble_http_hooks_t *hooks); // hooks may be NULL

#ifdef __cplusplus
}
#endif
