#pragma once
// Between the files of core/. Runs in the worker task, except where noted.
#include "ble_int.h"
#include "cJSON.h"

// ---- ble_dev.c ----
ble_dev_t *ble_dev_new(const uint8_t mac[6]);  // at the end of the table; NULL = no memory
void ble_dev_remove(ble_dev_t *d);             // out of the table and freed
int ble_dev_count(bool gone);
// Another table (import): p[n] from ble_dev_alloc(), the list from malloc(). The old one is returned in the same variables.
void ble_dev_swap(ble_dev_t ***p, int *n);
ble_dev_t *ble_dev_alloc(const uint8_t mac[6]);
void ble_dev_free_list(ble_dev_t **p, int n);
ble_slot_t *ble_slot(ble_slot_t *v, uint8_t *n, uint8_t prop, uint8_t inst, bool *added); // finds or appends; NULL = full
void ble_dev_restart(ble_dev_t *d);            // added or switched on: the time until "offline" starts now
void ble_dev_disabled(ble_dev_t *d);
void ble_dev_web(ble_dev_t *d);                // ble_dev to the browser, soon
void ble_dev_adv(const uint8_t mac[6], int8_t rssi, const uint8_t *data, size_t len);
void ble_dev_all_offline(void);                // the scan is over
void ble_dev_tick(void);                       // about every 100 ms, also calls ble_mqtt_tick()

// ---- ble_store.c ----
void ble_store_load(const char *root);         // fills the empty table
const char *ble_store_save(void);              // now; NULL = done, else the reason
void ble_store_dirty(void);                    // in 5 s
void ble_store_tick(void);
bool ble_store_failed(void);                   // the last write failed, or the file cannot be read
const char *ble_json_fields(const cJSON *j, ble_dev_t *d); // name, enabled, key, body as far as they are there; NULL = fine, else the reason
bool ble_json_mac(const cJSON *j, uint8_t mac[6]);         // member "mac"

// ---- ble_cmd.c ----
void ble_cmd_run(const char *name, const char *json, int len, ble_reply_t *reply);
void ble_nearby_adv(const uint8_t mac[6], int8_t rssi, const ble_decoded_t *r);
bool ble_nearby_on(void);
void ble_cmd_tick(void);                       // end of the search, ble_status
void ble_cmd_reset(void);                      // start: forget the search and the counters
extern uint32_t ble_adv_count;

// ---- ble_task.c (host_test has its own) ----
void ble_lock(void);   // values and table against xzg_ble_get() / xzg_ble_online() of other tasks; short, no calls inside
void ble_unlock(void);
bool ble_started(void);                        // any task
esp_err_t ble_run(void (*fn)(void *), void *arg); // any task but the worker: runs fn in the worker and waits
bool ble_running(void);                        // NimBLE was started
const char *ble_scan_err(void);                // "noMem", "scan" or NULL
void ble_scan_search(bool on);                 // active scan
