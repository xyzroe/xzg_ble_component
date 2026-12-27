// REST API: every request becomes one command of the command layer
#include <stdlib.h>
#include <string.h>
#include "ble_http.h"
#include "xzg_ble.h"

#define PREFIX "/api/ble/"

static const char *status_of(const char *reason)
{
    static const struct { const char *r, *s; } t[] = {
        {"notFound", "404 Not Found"}, {"unknownCmd", "404 Not Found"}, {"exists", "409 Conflict"}, {"full", "409 Conflict"},
        {"notRunning", "409 Conflict"}, {"tooLong", "413 Payload Too Large"}, {"noStorage", "507 Insufficient Storage"},
        {"noMem", "500 Internal Server Error"},
    };
    for (size_t i = 0; i < sizeof(t) / sizeof(t[0]); i++)
        if (!strcmp(t[i].r, reason)) return t[i].s;
    return "400 Bad Request";
}

static void head(httpd_req_t *r)
{
    httpd_resp_set_type(r, "application/json");
    httpd_resp_set_hdr(r, "Cache-Control", "no-store");
}

static esp_err_t fail(httpd_req_t *r, const char *reason) // failed before the command layer
{
    head(r);
    httpd_resp_set_status(r, status_of(reason));
    httpd_resp_sendstr_chunk(r, "{\"event\":\"error\",\"cmd\":\"http\",\"reason\":\"");
    httpd_resp_sendstr_chunk(r, reason);
    httpd_resp_sendstr_chunk(r, "\"}");
    return httpd_resp_sendstr_chunk(r, NULL);
}

static esp_err_t run(httpd_req_t *r, const char *name, const char *js, int len)
{
    ble_reply_t rep = {0};
    const esp_err_t e = xzg_ble_command(name, js, len, &rep);
    if (e || !rep.json)
    {
        xzg_ble_reply_free(&rep);
        return fail(r, e == ESP_ERR_INVALID_STATE ? "notRunning" : "noMem");
    }
    head(r);
    if (rep.reason) httpd_resp_set_status(r, status_of(rep.reason));
    const esp_err_t ret = httpd_resp_sendstr(r, rep.json);
    xzg_ble_reply_free(&rep);
    return ret;
}

static void cmd_of(const httpd_req_t *r, char name[16]) // the last part of the path, without the query
{
    const char *p = r->uri + strlen(PREFIX);
    const size_t n = strcspn(p, "?");
    name[0] = 0;
    if (n >= 16) return;
    memcpy(name, p, n);
    name[n] = 0;
}

static esp_err_t on_get(httpd_req_t *r)
{
    char name[16];
    cmd_of(r, name);
    if (strcmp(name, "status") && strcmp(name, "devices") && strcmp(name, "nearby")) return fail(r, "unknownCmd");
    return run(r, name, NULL, 0);
}

static esp_err_t on_post(httpd_req_t *r)
{
    char name[16];
    cmd_of(r, name);
    if (r->content_len > BLE_JSON_MAX) return fail(r, "tooLong");
    char *b = malloc(r->content_len + 1);
    if (!b) return fail(r, "noMem");
    size_t n = 0;
    int slow = 0;
    while (n < r->content_len)
    {
        const int k = httpd_req_recv(r, b + n, r->content_len - n);
        if (k == HTTPD_SOCK_ERR_TIMEOUT && ++slow < 3) continue;
        if (k <= 0) { free(b); return ESP_FAIL; }
        n += k;
    }
    b[n] = 0;
    const esp_err_t e = run(r, name, b, n);
    free(b);
    return e;
}

esp_err_t ble_http_register(httpd_handle_t server, const ble_http_hooks_t *hooks)
{
    static const httpd_uri_t get = {.uri = PREFIX "*", .method = HTTP_GET, .handler = on_get},
                             post = {.uri = PREFIX "*", .method = HTTP_POST, .handler = on_post};
    esp_err_t (*reg)(httpd_handle_t, const httpd_uri_t *) = hooks && hooks->register_uri ? hooks->register_uri : httpd_register_uri_handler;
    const esp_err_t e = reg(server, &get);
    return e ? e : reg(server, &post);
}
