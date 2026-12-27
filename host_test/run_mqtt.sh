#!/bin/sh
# MQTT topics, discovery and REST with address and undefined behaviour sanitizers. New golden files: UPDATE=1 host_test/run_mqtt.sh
set -e
cd "$(dirname "$0")"
mkdir -p build golden
F="-std=gnu11 -g -O1 -Wall -Wextra -Wno-unused-parameter -Wno-sign-compare -Wno-missing-field-initializers -fsanitize=address,undefined -fno-sanitize-recover=undefined"
DEC=$(ls ../parse/*.c | grep -v ble_ccm.c)
${CC:-cc} $F -DBLE_HOST_TEST -Istub -I../include -I../parse -I../core -I../mqtt -o build/test_mqtt test_mqtt.c ../mqtt/*.c ../api/ble_http.c ../core/ble_out.c $DEC -lm
./build/test_mqtt
python3 -I -c '
import glob, json
def no_dup(p):
    d = dict(p); assert len(d) == len(p), p; return d
f = glob.glob("golden/*.json") + glob.glob("build/all_*.json")
for n in f: json.load(open(n, encoding="utf-8"), object_pairs_hook=no_dup)
print(len(f), "configs and states are valid JSON without double keys")'
