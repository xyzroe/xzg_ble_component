# Interfaces of the BLE parser

Contract between the parser (`CONFIG_XZG_BLE_PARSE`), its host application and the outside world. The proxy is described in `include/xzg_ble_proxy.h`.
`T` = base topic of the host, `<id>` = MAC in lower case without colons (`a4c138010203`). A renamed device keeps its topics and entities.

## Host application
1. `ble_mqtt_set_io()`, then `xzg_ble_start()` **instead of** `xzg_ble_proxy_start()`: only one of them can own NimBLE. Neither wanted: `xzg_ble_release_memory()`.
2. `ble_http_register()` when the web server runs; `ble_mqtt_on_connect()` / `ble_mqtt_on_ha_birth()` from the MQTT event handler.
3. Started without the parser (proxy, off): `ble_mqtt_offline(root)` after an MQTT connect, once per start. Else its devices stay online with old values.
4. `notify` = browser stream, `change` = automations. `xzg_ble_export()` / `xzg_ble_import()` = backup.

## Values
`include/ble_props.h` is the only list: JSON key, kind, decimals, unit, Home Assistant class, HOMEd name. The decoders convert to its unit
(lb to kg, mm to m, mL to L, mbar to hPa); numbers that do not fit into 32 bits are limited to INT32_MAX.
- Key of a second value of the same kind in one advertisement: `temperature_2`, `button_3`.
- `on/off` values: `true` = open, wet, detected, unlocked, low battery, unsafe.
- A value without an "off" in its protocol (motion of some MiBeacon sensors) is switched off by the core after `off_s`.
- A device keeps the list of the values it ever sent (at most 16) in `devices.json`: after a restart its entities stay complete.

## Presence and availability
- Sensors: online with the first packet, offline after `avail_min` without one. After a restart nothing is published until the first packet or that time.
- Beacons, keyfobs and devices without a known format (`generic`, `ibeacon`, `eddystone`, `itag`) get the value `presence` instead: `true` / `false` with the same time. Their availability stays `online`.

## MQTT
| Topic | Retained | Payload |
|---|---|---|
| `T/ble/<id>/state` | yes, not while an event is shown | `{"rssi":-67,"temperature":21.4,"door":false,"button":"idle"}`. Always all values of the device; `null` = not received since the start |
| `T/ble/<id>/event/<key>` | no | `{"event_type":"press"}`, with steps `{"event_type":"rotate_left","steps":3}`. `<key>` = `button`, `button_2`, `dimmer`, `command` |
| `T/ble/<id>/avail` | yes | `online` / `offline` |

States of one device are at least `pub_s` apart; on/off changes and events are sent at once. `rssi` alone does not cause a message.
In the state an event is shown for 1 s, then `"idle"`: HOMEd does not report an unchanged value, so the same button twice would be lost.
A disabled device is `offline` and sends nothing; its configs stay. A deleted device: empty retained messages for state, availability and configs.
Nothing is subscribed. QoS 0, the empty messages that remove something QoS 1.

## Home Assistant
One retained device config per device: `<ha prefix>/device/<gateway id>-ble_<id>/config`.
```json
{"dev":{"ids":["XZG-1A2B-ble_a4c138010203"],"cns":[["bluetooth","A4:C1:38:01:02:03"]],"name":"Kitchen","mdl":"LYWSD03MMC","via_device":"XZG-1A2B"},
 "o":{"name":"xzg_ble_component"},"stat_t":"XZG/ble/a4c138010203/state",
 "avty":[{"t":"XZG/status"},{"t":"XZG/ble/a4c138010203/avail"}],"avty_mode":"all",
 "cmps":{
  "temperature":{"p":"sensor","name":"Temperature","uniq_id":"XZG-1A2B-ble_a4c138010203-temperature","val_tpl":"{{ value_json.temperature }}","dev_cla":"temperature","unit_of_meas":"°C","stat_cla":"measurement","sug_dsp_prc":2},
  "door":{"p":"binary_sensor","name":"Door","uniq_id":"XZG-1A2B-ble_a4c138010203-door","val_tpl":"{{ value_json.door }}","pl_on":"True","pl_off":"False","dev_cla":"door"},
  "button":{"p":"event","name":"Button","uniq_id":"XZG-1A2B-ble_a4c138010203-button","stat_t":"XZG/ble/a4c138010203/event/button","dev_cla":"button","evt_typ":["press","double_press"]},
  "rssi":{"p":"sensor","name":"RSSI","uniq_id":"XZG-1A2B-ble_a4c138010203-rssi","val_tpl":"{{ value_json.rssi }}","dev_cla":"signal_strength","unit_of_meas":"dBm","stat_cla":"measurement","ent_cat":"diagnostic","en":false}}}
```
| Kind | Component | Rules |
|---|---|---|
| number | `sensor` | `dev_cla`, `unit_of_meas`, `stat_cla`, `sug_dsp_prc` = decimals (left out when 0), as in the table |
| on/off | `binary_sensor` | JSON `true` is `True` in a template, `null` is `None` = unknown |
| event | `event` | own topic, `evt_typ` = all words of `ble_event_mask()`, `dev_cla` `button` only for buttons |
| time | `sensor`, `timestamp` | ISO 8601, UTC |
| text, version | `sensor` | no class, no `stat_cla` |

`BLE_F_DIAG` = `"ent_cat":"diagnostic"`, `BLE_F_OFF` = `"en":false`. Absent columns are left out. Name = key with spaces, first letter upper case
(`CO2`, `PM2.5`, `PM10`, `TVOC`, `UV`, `URL`, `UUID`, `RSSI` as written here), number of the second value behind it.

## HOMEd
One definition per device for the Custom service 2.2.0 or newer: `<homed prefix>/custom/ble_<gateway id in lower case>_<id>`.
```json
{"name":"Kitchen (XZG-1A2B a4c138010203)","real":true,"availabilityTopic":"XZG/ble/a4c138010203/avail",
 "exposes":["temperature","contact","action","rssi"],
 "options":{"temperature":{"type":"sensor","class":"temperature","state":"measurement","unit":"°C","round":2},"contact":{"type":"binary","class":"opening"},"action":{"type":"sensor"},"rssi":{"type":"sensor","class":"signal_strength","state":"measurement","unit":"dBm","diagnostic":true}},
 "bindings":{"temperature":{"inTopic":"XZG/ble/a4c138010203/state","inPattern":"{{ json.temperature }}"},"contact":{"inTopic":"XZG/ble/a4c138010203/state","inPattern":"{{ json.opening }}"},"action":{"inTopic":"XZG/ble/a4c138010203/state","inPattern":"{{ json.button }}"},"rssi":{"inTopic":"XZG/ble/a4c138010203/state","inPattern":"{{ json.rssi }}"}}}
```
- Name of an expose = last column of the table, `_2` for the second value. No other `_`: HOMEd takes it as the number of a channel.
- `type` is `binary` for on/off, else `sensor`; always sent, because some names have another default type in HOMEd. `state`: `measurement`, `total`, `increasing`.
- `null` is ignored by HOMEd: the last value stays.
- HOMEd refuses a second device with the same name, so the name contains the gateway and the MAC. It keeps the first name after a rename.
- One availability topic only: the gateway going offline is not seen by HOMEd.

## Commands and REST
`xzg_ble_command(name, json)` = `GET` / `POST /api/ble/<name>`, JSON answers, `Cache-Control: no-store`.

| Name | Method | Body | Answer |
|---|---|---|---|
| `status` | GET | | Status |
| `devices` | GET | | `{"devices":[Device, ...]}` |
| `nearby` | GET | | `{"left":120,"devices":[Nearby, ...]}`; every call searches 120 s longer (active scan) |
| `add` | POST | `{"mac":"A4:C1:38:01:02:03","name":"Kitchen","key":"..","body":{..}}` | Device. Only `mac` is needed; also a MAC that is not in the nearby list. Default name: name in the advertisement, model, `<id>` |
| `set` | POST | `{"mac":"..","name":"..","enabled":true,"key":"..","body":{..}}` | Device. Missing fields stay; `"key":""` and `"body":null` delete |
| `delete` | POST | `{"mac":".."}` | `{"ok":true}` |

```json
Status  {"running":true,"scanning":true,"rate":12,"devices":5,"online":4,"max":32,"nearby":0,"err":null}
Device  {"mac":"A4:C1:38:01:02:03","id":"a4c138010203","name":"Kitchen","fmt":"bthome","model":"","enabled":true,"online":true,"enc":"none","key":false,
         "rssi":-67,"age":3,"body":{"height":180,"born":1985,"sex":"m"},"vals":[{"p":"temperature","i":1,"k":"num","v":21.4,"u":"°C"}]}
Nearby  {"mac":"..","name":"ATC_010203","fmt":"pvvx","model":"LYWSD03MMC","enc":"need","rssi":-71,"age":1,"vals":[]}
```
- `rate` = advertisements per second, `nearby` = seconds left of the search, `err`: `null`, `noMem`, `scan`, `noStorage`.
- `enc`: `none` = not encrypted, `need` = key missing, `bad` = wrong key, `ok`. `key` = a key is stored; the key itself is never returned.
- `k`: `num bin event text time ver`; `v` `null` = nothing yet, for an event: none is shown. `fmt`: see `BLE_FMTS`. `body` only when set, `rssi` / `age` (s) `null` before the first packet.
- `key`: 32 hex digits, or 24 (old Xiaomi devices). `body` (scales, for body fat): `height` 100-220 cm, `born` year, `sex` `m` / `f`.
- Nearby: at most 16 devices that are not added yet and have a known format or a name; the weakest without a format goes first. Kept only while searching.

Errors: `{"event":"error","cmd":"add","reason":"exists"}`. `notFound` `unknownCmd` 404; `exists` `full` `notRunning` 409; `tooLong` 413; `noStorage` 507; `noMem` 500;
`badJson` `badMac` `badName` (empty, over 63 bytes, control characters) `badKey` `badBody` 400. `notRunning` = `xzg_ble_start()` was not called. Without enough
memory for the scan the devices can still be edited (`running` `false`, `err` `noMem`).

Browser stream: `ble_status` (Status) on changes and at most every 5 s, `ble_dev` (Device) on changes, at most once per second and device, `{"mac":"..","gone":true}` when deleted.

## devices.json
`<root>/devices.json`, replaced atomically (`.tmp`, fsync, rename), 5 s after a change of the values list, at once after a command.
```json
{"v":1,"disc":3,"devices":[{"mac":"A4:C1:38:01:02:03","name":"Kitchen","fmt":"bthome","model":"","enabled":true,"key":"0123..","body":{"height":180,"born":1985,"sex":"m"},"vals":["temperature","temperature_2","button"]}]}
```
`disc` = `BLE_DISC_*`; `"gone":true` marks a deleted device whose retained messages are not cleared yet. Values are not stored. The backup is the same JSON **with the keys**, without `disc` and `gone`.

## Automations
`change` in `xzg_ble_config_t`: every changed value and every event, in the worker task after decoding and removal of repeats, before MQTT and without waiting for `pub_s`.
Trigger "BLE value" = `mac`, `prop`, `inst`, compare with `raw`; trigger "BLE event" = the same with `raw & 0xFF` = `ble_event_t`, `raw >> 8` = steps.
Condition: `xzg_ble_get()`, any task.
