#!/bin/sh
# py_test against the API server on this computer with a fake GATT backend. PY = Python with py_test/requirements.txt, SSL = OpenSSL
set -e
cd "$(dirname "$0")"
PY=${PY:-$HOME/xzg_development/blproxy-venv/bin/python}
make -s -f Makefile.server asan SSL="${SSL:-/opt/local}"
./server_main_asan --port 6071 --fake-gatt > /dev/null 2>&1 &
trap 'kill $!' EXIT
sleep 2
cd ../py_test
S="127.0.0.1 --port 6071"
U=12345678-1234-5678-1234-56789abcdef1
$PY check_basic.py $S
$PY check_gatt.py $S AA:BB:CC:00:00:01 --uuid $U --write 4142 --response --read --notify 3.5 --min-notify 3
$PY check_gatt.py $S AA:BB:CC:00:00:02 --expect-fail
$PY check_gatt.py $S AA:BB:CC:00:00:01 --owner-test
$PY check_bleak.py $S --notify 3.5 --min-notify 3
