# Changelog

All notable changes to this component are documented here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and the project uses [Semantic Versioning](https://semver.org/).

## [Unreleased]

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
