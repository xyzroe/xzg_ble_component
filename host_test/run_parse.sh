#!/bin/sh
# Decoders with address and undefined behaviour sanitizers: every test_parse_*.c (or the names given) against all decoders.
# SSL=/path: OpenSSL for AES-CCM (default: MacPorts)
set -e
cd "$(dirname "$0")"
mkdir -p build
SSL=${SSL:-/opt/local}
F="-std=gnu11 -g -O1 -Wall -Wextra -Wno-unused-parameter -Wno-sign-compare -Wno-unused-function -Wno-missing-field-initializers -fsanitize=address,undefined -fno-sanitize-recover=undefined"
for T in ${*:-test_parse_*.c}; do
    B=build/$(basename "$T" .c)
    ${CC:-cc} $F -DBLE_CCM_OPENSSL -DBLE_HAVE_CCM -Istub -I../include -I../parse -I../core -I"$SSL/include" -o "$B" "$T" ../parse/*.c ../core/ble_out.c -L"$SSL/lib" -lcrypto -lm -Wl,-rpath,"$SSL/lib"
    "./$B"
done
