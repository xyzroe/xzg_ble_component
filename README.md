<div align="center">

# xzg_ble_component

**Bluetooth LE for ESP-IDF (NimBLE): an ESPHome Bluetooth proxy, and a parser that reads sensors, buttons, scales and beacons on the device.**

<a href="https://github.com/xyzroe/xzg_ble_component/releases"><img src="https://img.shields.io/github/v/release/xyzroe/xzg_ble_component" alt="GitHub version"></img></a>
<a href="https://github.com/xyzroe/xzg_ble_component/actions/workflows/ci.yml"><img src="https://img.shields.io/github/actions/workflow/status/xyzroe/xzg_ble_component/ci.yml?label=ci" alt="CI"></img></a>
<a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-yellow" alt="License"></img></a>
<a href="https://github.com/espressif/esp-idf"><img src="https://img.shields.io/badge/ESP--IDF-%E2%89%A5%206.1-red" alt="ESP-IDF"></img></a>
<a href="#-supported-hardware"><img src="https://img.shields.io/badge/targets-ESP32%20%7C%20ESP32--S3-blue" alt="Targets"></img></a>
<a href="https://github.com/xyzroe/xzg_ble_component/issues"><img src="https://img.shields.io/github/issues/xyzroe/xzg_ble_component" alt="GitHub Issues"></img></a>

</div>

## 📖 About

An ESP-IDF component (NimBLE) with two uses. Both can be built in, the application starts one of them:

| | Proxy | Parser |
|---|---|---|
| What it does | the ESP32 is a remote Bluetooth adapter ([ESPHome Bluetooth proxy](https://esphome.io/components/bluetooth_proxy.html)) | the ESP32 decodes the advertisements itself |
| Result goes to | Home Assistant, ESPHome native API (TCP :6053, optional Noise encryption) | MQTT with Home Assistant and HOMEd discovery, REST, C callback |
| Connections to devices | yes (GATT) | no, only what they advertise |
| Header | `xzg_ble_proxy.h` | `xzg_ble.h` |
| Build switch | `CONFIG_XZG_BLE_PROXY` | `CONFIG_XZG_BLE_PARSE` |

The component has **no UI, no settings and no network-stack policy**: your application fills a config struct and calls one function.
The parser keeps its list of devices in one file in a directory of the application.

## ⭐ Features

**Parser**

- 🌡️ BTHome v1/v2, Xiaomi MiBeacon, ATC1441 / pvvx, Mi scales (with body fat), iBeacon, Eddystone, iTAG, standard services, Espruino: [docs/BLE_PROTOCOLS.md](docs/BLE_PROTOCOLS.md)
- 🔐 Encrypted BTHome, MiBeacon and ATC / pvvx with the key of the device
- 🏠 Home Assistant and HOMEd discovery that fits each value: sensors with class and unit, on/off sensors, button events
- 🔎 Search of nearby devices, up to 32 added devices, availability and presence
- 🔁 Repeated packets are dropped by their number, so a press is one event
- 🤖 Callback with every changed value and event for automations; export and import for backups

**Proxy**

- 📡 Raw advertisement forwarding with RSSI filter, de-duplication, rate limit, MAC allow/deny lists and batching
- 🔗 Active GATT connections: services, read, write, notify, pair / unpair / clear cache (Just Works bonding)
- 🔄 Scanner mode (passive/active) switchable from Home Assistant
- 📊 Diagnostic entities: scanning switch, advert rate, dropped adverts, connections, uptime, free heap, clients
- 🔐 Optional Noise encryption (`encryption: key`, base64 32-byte PSK)
- 🔎 Optional mDNS `_esphomelib._tcp` advertisement for auto-discovery
- 🛡️ Optional connection filter callback (IP allow lists, ...)

## 🧩 Supported hardware

- ESP-IDF >= 6.1 (see `idf_component.yml`)
- Targets: `esp32`, `esp32s3` (other targets: untested)
- NimBLE enabled (`CONFIG_BT_NIMBLE_ENABLED=y`)
- Dependencies `espressif/mdns` and `espressif/cjson` (pulled automatically)
- RAM, proxy: about 40 KB heap for the API server + Bluetooth stack
- RAM, both: Bluetooth starts only with `CONFIG_XZG_BLE_MIN_FREE_HEAP` bytes of free internal heap. From one minute after the start it stops until the next
  restart when the rest of the firmware is short of memory for 10 s (`XZG_BLE_LOW_HEAP`, `XZG_BLE_LOW_BLOCK`); the status then says `noMem`. The devices of the parser can still be edited
- The proxy implements ESPHome native API `XZG_BLE_PROXY_API_VERSION` (see header); it has to be raised when Home Assistant raises its minimum

## 🚀 Quick start

Use the component as a git dependency in the `idf_component.yml` of your main component (it is not published to the ESP Component Registry):

```yaml
dependencies:
  xyzroe/xzg_ble_component:
    git: https://github.com/xyzroe/xzg_ble_component.git
    version: v0.3.0   # tag, branch or commit
```

Enable NimBLE in `sdkconfig.defaults` (see [`examples/basic/sdkconfig.defaults`](examples/basic/sdkconfig.defaults)):

```text
CONFIG_BT_ENABLED=y
CONFIG_BT_NIMBLE_ENABLED=y
CONFIG_BT_NIMBLE_ROLE_OBSERVER=y
CONFIG_BT_NIMBLE_ROLE_CENTRAL=y
CONFIG_BT_NIMBLE_MAX_CONNECTIONS=3
```

### Proxy

```c
#include "xzg_ble_proxy.h"

// after the network stack is up (Wi-Fi/Ethernet netif initialised)
xzg_ble_proxy_config_t cfg = XZG_BLE_PROXY_CONFIG_DEFAULT();
cfg.node_name = "living-room-proxy";
cfg.rssi_min = -95;
ESP_ERROR_CHECK(xzg_ble_proxy_start(&cfg));

// after mdns_init(): lets Home Assistant discover the proxy
xzg_ble_proxy_mdns_register();
```

A complete Wi-Fi application is in [`examples/basic`](examples/basic).

### Parser

```c
#include "xzg_ble.h"
#include "ble_mqtt.h"
#include "ble_http.h"

static const ble_mqtt_io_t io = {     // your MQTT client and discovery settings
    .pub = my_publish, .base = my_base_topic, .device_id = my_device_id,
    .ha_enabled = my_ha_on, .homed_enabled = my_homed_on,
};
ble_mqtt_set_io(&io);
const xzg_ble_config_t cfg = {
    .root = "/persist/ble",           // directory for devices.json
    .avail_min = 30, .pub_s = 10,
    .change = on_change,              // optional: automations
};
ESP_ERROR_CHECK_WITHOUT_ABORT(xzg_ble_start(&cfg));

ble_http_register(server, NULL);      // REST API /api/ble/*; NULL = no login check
// in your MQTT event handler: ble_mqtt_on_connect(), ble_mqtt_on_ha_birth()
```

Then list and add devices: `GET /api/ble/nearby`, `POST /api/ble/add {"mac":"A4:C1:38:01:02:03","name":"Kitchen"}`.
Topics, discovery, REST, errors: [docs/BLE_INTERFACES.md](docs/BLE_INTERFACES.md).

## 🏗️ Architecture

```mermaid
flowchart LR
  HA[Home Assistant] <-->|ESPHome native API, TCP :6053, optional Noise| API[API server task]
  API --> F[Filter / batching]
  API <--> G[GATT client]
  F --- N[NimBLE host]
  G --- N
  APP[Your application] -->|xzg_ble_proxy_start + config| API
  N2[NimBLE scan] --> D[Decoders] --> C[Devices, repeats, presence] --> M[MQTT, HA + HOMEd discovery]
  C --> R[REST, browser stream]
  C --> A[Callback: automations]
  APP -->|or xzg_ble_start + config| C
```

Your application owns Wi-Fi/Ethernet, settings and UI; the component owns the scan and what follows it.
Pure-C protocol, decoder, device and discovery code is separated from the NimBLE glue so it can be tested on the host.

## ⚙️ Configuration

| Option | Default | Description |
|---|---|---|
| `XZG_BLE_PROXY` | y | Build the proxy (needs `BT_NIMBLE_ENABLED`; selects mbedTLS ChaCha20-Poly1305) |
| `XZG_BLE_PROXY_MAX_CLIENTS` | 2 | Maximum simultaneous API clients (1-4, about 4.5 KB RAM each) |
| `XZG_BLE_PROXY_TX_QUEUE` | 3072 | Per-client transmit queue size in bytes (1024-16384) |
| `XZG_BLE_PROXY_TASK_STACK` | 7168 | API task stack in bytes (4096-16384); Noise adds about 2 KB automatically |
| `XZG_BLE_PROXY_TASK_PRIORITY` | 4 | API task priority (1-20) |
| `XZG_BLE_PROXY_MDNS` | y | mDNS advertisement support (needs `espressif/mdns`) |
| `XZG_BLE_PARSE` | y | Build the parser (selects mbedTLS AES-CCM). Off: none of its code is linked |
| `XZG_BLE_PARSE_MAX_DEV` | 32 | Maximum number of devices (1-128, about 0.5 KB heap each) |
| `XZG_BLE_PARSE_TASK_STACK` | 5120 | Stack of the worker task in bytes |
| `XZG_BLE_PARSE_TASK_PRIO` | 4 | Priority of the worker task (1-20) |
| `XZG_BLE_MIN_FREE_HEAP` | 40000 | Free internal heap needed to start the proxy or the parser |
| `XZG_BLE_LOW_HEAP` | 10240 | Bluetooth stops when the free internal heap stays below for 10 s; 0 = off |
| `XZG_BLE_LOW_BLOCK` | 6144 | The same for the largest free block; 0 = off |

## 🔌 Integration API

- `xzg_ble_proxy_start(const xzg_ble_proxy_config_t *)`: start the proxy; fill the config from `XZG_BLE_PROXY_CONFIG_DEFAULT()`
- `xzg_ble_proxy_mdns_register()`: advertise `_esphomelib._tcp` (call after `mdns_init()` and after start)
- `xzg_ble_proxy_get_status()`, `xzg_ble_proxy_get_devices()`: data for your own UI
- `cfg.accept_cb`: connection filter callback (IP allow lists, ...)
- `xzg_ble_start(const xzg_ble_config_t *)`: start the parser instead of the proxy
- `xzg_ble_command()`: list, add, change, delete devices (the commands of the REST API); `xzg_ble_get()`: last value
- `xzg_ble_export()` / `xzg_ble_import()`: backup of the devices **with their keys**
- `ble_mqtt_offline()` (`ble_mqtt.h`): the application starts without the parser, its devices must not stay "online"
- `xzg_ble_release_memory()` (`xzg_ble.h`): if neither is wanted, call it early in `app_main()` to give about 100 KB of Bluetooth controller DRAM back to the heap (until the next reboot)

All options are documented in [`include/xzg_ble_proxy.h`](include/xzg_ble_proxy.h) and [`include/xzg_ble.h`](include/xzg_ble.h).

## 🧪 Tests

- `host_test/`: decoders, devices and store, MQTT, discovery and REST of the parser; protocol buffers, framing, messages, filter, Noise (against a `noiseprotocol` client), API server with a fake GATT backend. Needs a C compiler; the server and Noise tests need OpenSSL (`SSL=/path` overrides `/opt/local`). See [`host_test/README.md`](host_test/README.md).
- `py_test/`: end-to-end checks against a real device or the host server with `aioesphomeapi`/`bleak`, see [`py_test/README.md`](py_test/README.md).

- `tools/advertiser/`: ESP32 firmware that simulates 53 devices of all formats, see [its README](tools/advertiser/README.md).

### ⚠️ Known limitations

- The parser was tested with simulated devices over the air, not with real sensors.
- One text value per device: an Eddystone beacon that sends UID and URL shows only the first.
- Noise on ESP32 needs mbedTLS ChaCha20-Poly1305 (selected by Kconfig); verified on hardware with aioesphomeapi.
- Pairing is untested on real peripherals.

## 🤝 Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md). Changes are listed in [CHANGELOG.md](CHANGELOG.md); security issues: [SECURITY.md](SECURITY.md).

## 📄 License

[MIT](LICENSE). Sources of the formats and test packets: [docs/BLE_PROTOCOLS.md](docs/BLE_PROTOCOLS.md#sources)

## 💖 Support

If you find this project useful and want to support further development, you can sponsor or donate to the author:

<p align="center">
  <a href="https://github.com/sponsors/xyzroe" title="GitHub Sponsors"><img alt="GitHub Sponsors" src="https://img.shields.io/github/sponsors/xyzroe" style="margin:6px;"/></a>
  <a href="https://www.buymeacoffee.com/xyzroe" title="Buy Me a Coffee"><img alt="Buy Me a Coffee" src="https://img.shields.io/badge/Buy%20me%20a%20coffee-%23FFDD00.svg?logo=buy-me-a-coffee&logoColor=black" style="margin:6px;"/></a>
  <a href="https://www.paypal.com/paypalme/xyzroe" title="PayPal Me"><img alt="PayPal" src="https://img.shields.io/badge/PayPal-Donate-blue.svg?logo=paypal" style="margin:6px;"/></a>
  <a href="https://nowpayments.io/donation/xyzroe" title="Crypto donation via NOWPayments"><img alt="NOWPayments" src="https://img.shields.io/badge/Crypto-NOWPayments-purple.svg?logo=bitcoin" style="margin:6px;"/></a>
</p>

## 🤖 Made with AI

This component was designed, written and tested with AI agents running on [OpenClaw](https://github.com/openclaw/openclaw).
Models: Claude Opus 5.5, Claude Sonnet 5.5 (main model and subagent workhorse) and Claude Haiku 5.5 (Anthropic); GLM 5.4 and GLM 5.3 Flash (Z.ai). Maintained by [xyzroe](https://github.com/xyzroe); provided as is, use at your own risk.
