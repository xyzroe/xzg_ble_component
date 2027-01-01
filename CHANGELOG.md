# Changelog

All notable changes to this component are documented here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and the project uses [Semantic Versioning](https://semver.org/).

## [Unreleased]

## [0.5.0] - 2027-01-02

- Change: the proxy allocates the buffers of an API client (noise state, receive and transmit queue, ~4.6 KB with
  the default 3 KB queue) when the client connects and frees them when it goes. Before, all client slots were
  reserved when the proxy started: a 9.3 KB block on a default ESP32 build, with no client connected. A client that
  cannot get the memory is rejected and logged (#14, xyzroe/XZG#371).

## [0.4.1] - 2026-12-30

- Fix: safer Bluetooth stop (stop, pause, give up). Discovery is cancelled and waited for (at most 300 ms), the host is
  stopped and the controller is disabled BEFORE the host, its HCI transport and its NPL event pool are freed.
  `nimble_port_deinit()` of ESP-IDF 6.1.1 frees the host first, so HCI events the controller still sent could find an
  empty pool (`assert npl_freertos_event_init` in btController). The memory is still freed and Bluetooth starts again.
  Probable cause of the crash, it was not reproduced (#11).
- Fix: switching the proxy between active and passive scan restarts the discovery only, not the whole Bluetooth
  stack; a request for the mode already in use does nothing.
- Change: at most 4 GATT commands wait for the BLE host (was 12, new option `CONFIG_XZG_BLE_GATT_CMDQ`), so they
  cannot use up the NimBLE event pool the controller needs.

## [0.4.0] - 2026-12-30

- New: `xzg_ble_pause()` / `xzg_ble_resume()` / `xzg_ble_paused()`: a short pause of the proxy or the parser that gives the heap of
  NimBLE back (host and controller, not the static memory), e.g. for TLS on boards without PSRAM. GATT links are dropped, API clients
  of the proxy are closed and connect again, values of the parser are kept. Nested pauses are counted; Bluetooth starts again by
  itself after `max_ms` when a resume is missing.

## [0.3.0] - 2026-12-27

- About 10 KB less internal RAM for the proxy on boards with PSRAM: the API server and the advertisement ring go there.
- New: Bluetooth stops until the next restart, and gives its memory back, when the rest of the firmware is short of internal memory
  for 10 seconds (`CONFIG_XZG_BLE_LOW_HEAP`, `CONFIG_XZG_BLE_LOW_BLOCK`). Both modes report `noMem`: `err` in `xzg_ble_proxy_status_t` and in the status of the parser.
- Fix: the device restarted after some dozens of GATT commands (read, write, notify, connect): each one took an event of NimBLE for good.
- Changed: the proxy checks `CONFIG_XZG_BLE_MIN_FREE_HEAP` at the start too, as the parser does.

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
