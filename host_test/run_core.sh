#!/bin/sh
# Core (devices, store, commands) with address and undefined behaviour sanitizers. The decoders are replaced by the ones in test_core.c.
set -e
cd "$(dirname "$0")"
mkdir -p build/core
F="-std=gnu11 -g -O1 -Wall -Wextra -Wno-unused-parameter -Wno-sign-compare -Wno-missing-field-initializers -Wno-deprecated-declarations -fsanitize=address,undefined -fno-sanitize-recover=undefined"
printf '#pragma once\n#define ESP_LOGE(t, ...) ((void)(t))\n#define ESP_LOGW ESP_LOGE\n#define ESP_LOGI ESP_LOGE\n' > build/core/esp_log.h
I="-Ibuild/core -Istub -Ivendor -I../include -I../parse -I../core -I../src"
${CC:-cc} $F $I -Dfwrite=t_fwrite -Drename=t_rename -include stdio.h -c ../core/ble_store.c -o build/core/store.o
${CC:-cc} $F $I -o build/core/test test_core.c build/core/store.o ../core/ble_dev.c ../core/ble_cmd.c ../core/ble_out.c \
    ../parse/ble_parse.c ../parse/ble_props.c ../src/ble_filter.c vendor/cJSON.c -lm
./build/core/test
