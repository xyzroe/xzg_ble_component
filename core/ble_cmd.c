// Commands. Stub: task P3
#include <stdlib.h>
#include "ble_int.h"
esp_err_t xzg_ble_command(const char *name, const char *json, int len, ble_reply_t *reply)
{
    *reply = (ble_reply_t){0};
    return ESP_ERR_INVALID_STATE;
}
void xzg_ble_reply_free(ble_reply_t *reply) { free(reply->json); reply->json = NULL; }
