/* Pause of Bluetooth (internal): the task that owns NimBLE (proxy API task or parser worker) calls ble_pause_poll() every round. */
#pragma once
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "ble_pause_sm.h"

void ble_pause_owner(TaskHandle_t t); /* the task that stops and starts NimBLE; NULL = none (pause not possible) */
bp_do_t ble_pause_poll(void);         /* BP_STOP / BP_START: do it, then ble_pause_done() */
void ble_pause_done(bool paused);     /* the owner has stopped (true) or started again (false) */
