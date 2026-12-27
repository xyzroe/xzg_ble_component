# Formats of the BLE parser

What `CONFIG_XZG_BLE_PARSE` decodes, how it is recognised, and what each format was checked with. Values, units and discovery classes: `include/ble_props.h`.

| Format (`fmt`) | Recognised by | Encrypted | Values |
|---|---|---|---|
| BTHome v2 (`bthome`) | service data `FCD2` | yes, 16-byte key | all object ids of [bthome.io](https://bthome.io/format/): sensors, on/off, buttons, dimmers, commands, text, raw, time |
| BTHome v1 (`bthome1`) | `181C`, encrypted `181E` | yes, 16-byte key | same table |
| Xiaomi MiBeacon v2-v5 (`mibeacon`) | `FE95` | yes: v4/v5 16-byte key, v2/v3 12-byte key | temperature, humidity, battery, light level, soil moisture and conductivity, formaldehyde, CO2, consumable, motion, occupancy, door, water leak, smoke, buttons, dimmers, weight, impedance |
| ATC1441 (`atc`), pvvx (`pvvx`) | `181A` and its length | yes, 16-byte key | temperature, humidity, battery, voltage (firmware for LYWSD03MMC and similar thermometers) |
| Mi scale 1 (`scale`) | `181D` | no | weight |
| Mi scale 2 (`scale2`) | `181B` | no | weight, impedance, body fat |
| iBeacon (`ibeacon`) | manufacturer data `004C`, `0215` | no | UUID, major, minor, power, estimated distance, presence |
| Eddystone (`eddystone`) | `FEAA` | no | UID or URL (the kind that is seen first), TLM: voltage, temperature, counter; distance, presence |
| iTAG key fobs (`itag`) | name or `FFE0` | no | presence. The button needs a connection and is not supported |
| Standard services (`std`) | `2A6E`, `2A6F`, `180F` / `2A19` | no | temperature, humidity, battery |
| Espruino, Puck.js (`espruino`) | manufacturer data `0590` with JSON | no | known names and short forms of them |
| Everything else (`generic`) | added by its MAC | | presence, RSSI |

## Keys
The key ("bindkey") is made when the device is paired with its app; it cannot be read from the advertisements. 32 hex digits, or 24 for MiBeacon v2/v3.
With a key stored, open BTHome and MiBeacon values of that address are ignored: anybody could send them.
MiBeacon v2/v3 has no check value, so a wrong key is only noticed when the lengths do not fit.

## Scales
Only stabilised values count. Body fat needs height, year of birth and sex of the person (`body`), the impedance, and the clock of the board. Formula:
Deurenberg, van der Kooy, Leenen, Weststrate, Seidell, *Sex and age specific prediction formulas for estimating body composition from bioelectrical impedance*,
Int J Obes 1991;15:17-25. It differs from the Mi app, and it is not a medical value.

## Limits
- The product id of MiBeacon gives the model (about 70 names, `parse/ble_mibeacon.c`). ATC / pvvx packets have no model: several thermometers send the same.
- Devices that change their address (phones, some tags) cannot be followed.
- One text value per device.
- Nothing connects to a device: only what it advertises is read.

## How it was checked
- Host tests with the published examples of the sources below, address and undefined-behaviour sanitizers, random packets.
- Over the air with `tools/advertiser`: 53 simulated devices, every format and every value, encrypted ones with test keys. **No real sensor was used.**

## Sources
This component is MIT. Facts (ids, lengths, factors, nonces) and test packets come from:
- [bthome.io](https://bthome.io/) and [bthome-ble](https://github.com/Bluetooth-Devices/bthome-ble) (MIT)
- [ble2homed](https://github.com/avaksru/ble2homed) (MIT)
- [ble_monitor](https://github.com/custom-components/ble_monitor) (MIT)
- [xiaomi-ble](https://github.com/Bluetooth-Devices/xiaomi-ble) (Apache-2.0)
- [ATC_MiThermometer](https://github.com/pvvx/ATC_MiThermometer) (description of the packets)
- [Eddystone](https://github.com/google/eddystone) (Apache-2.0)
