#!/bin/sh
# Host test of the BLE scanner teardown (src/ble_scan.c with recording fakes).
set -e
cd "$(dirname "$0")/.."
cc -std=gnu11 -Wall -Wextra -Werror -fsanitize=address,undefined -Wno-unused-function \
   -Ihost_test/stub_scan -Ihost_test/stub -Isrc -Iinclude \
   host_test/test_scan_stop.c src/ble_scan.c src/ble_filter.c -o /tmp/test_scan_stop
/tmp/test_scan_stop
