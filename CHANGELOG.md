# Changelog

All notable changes to this component are documented here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and the project uses [Semantic Versioning](https://semver.org/).

## [Unreleased]

## [0.2.1] - 2026-12-27

- Fix: the proxy API port accepts IPv6 clients as well as IPv4.

## [0.2.0] - 2026-12-27

- New: parser on the device (`CONFIG_XZG_BLE_PARSE`, `xzg_ble.h`), an alternative to the proxy at run time. It decodes BTHome v1/v2, Xiaomi MiBeacon,
  ATC1441 / pvvx, Mi scales with body fat, iBeacon, Eddystone, iTAG, standard services and Espruino, also encrypted advertisements with a key.
  Values go to MQTT with Home Assistant and HOMEd discovery for every kind of value; commands and nearby devices over REST and C.
  Callback for automations, export and import for backups. Formats: `docs/BLE_PROTOCOLS.md`, contract: `docs/BLE_INTERFACES.md`.
- New: `ble_mqtt_offline()` marks the devices of the parser offline when the host starts without it.
- New: `tools/advertiser`, ESP32 firmware that simulates 53 devices for tests.
- Breaking: one naming scheme. Component `xzg_ble_component`, proxy header `xzg_ble_proxy.h`, prefix `xzg_ble_proxy_` / `XZG_BLE_PROXY_`,
  Kconfig `CONFIG_XZG_BLE_PROXY_*`. The function that gives the Bluetooth memory back is `xzg_ble_release_memory()` in `xzg_ble.h`.

## [0.1.1] - 2026-12-22

- About 6 KB less static RAM: the advertisement filter and ring and the GATT tables are allocated by the first start,
  so firmware that keeps the proxy off does not pay for them. On boards with PSRAM the larger ones may go there.

## [0.1.0] - 2026-12-13

- Distributed as a git dependency only (not published to the ESP Component Registry).
- Initial release: ESPHome native API server (plaintext and Noise), advertisement forwarding with filtering,
  active GATT connections (services/read/write/notify/pair/unpair/clear cache), diagnostic entities,
  optional mDNS registration.
