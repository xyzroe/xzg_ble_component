# BLE test advertiser

ESP32 firmware that plays the sensors the parser knows: one after the other, each with its own random static address and its name in the
scan response. For tests without real sensors; not a part of the component build.

- `devices.py`: the description of all devices and packets. Makes `main/table.h`, the expected values and the table below: run it after a change.
- `main/main.c`: sends the packets, adds counters, encryption and tags, takes commands from the serial port (115200).
- `adv.py`: sends the commands and checks packets with the decoders of this checkout (`decode.c`).

## Build

ESP-IDF 6.1, any ESP32 with BLE:

    idf.py set-target esp32
    idf.py -p PORT flash

## Commands

`adv.py [-p PORT] COMMAND`, or type them in a terminal. The answer ends with `OK` or `ERR ...`. A restart brings back all devices and values.

| Command | |
|---|---|
| `list` | devices, on / off, their events |
| `only 1-8,20` / `only all` | send only these devices |
| `pause` / `resume` | nothing on air: offline tests |
| `press 13` / `press 13 2:double_press` | the first / this event of a device: one packet with one counter value for `burst` ms |
| `set 1 temperature -7.25` | changes a value in all packets of the device that have it (`true` / `false` for on / off) |
| `dwell 120` / `burst 1000` | ms per packet, ms per event |
| `dump 1-3` | the packets as hex, `@ address packet advertisement` |

One round of all devices takes about 11 s. The parser keeps 32 devices and lists 16 nearby: select groups with `only`. The counter goes up
with every packet and starts at a random number, so a restart is not taken for a repeat.

## Check

    ./adv.py check                    # every packet as the board makes it, over the serial port
    hcidump -R > air.txt              # on Linux with BlueZ, while `hcitool lescan --duplicates` runs
    ./adv.py check air.txt            # what came over the air; --events: the packets of `press` must be there too

Needs `pyserial`, a C compiler and OpenSSL (`SSL=/path`).

## Devices

The last byte of the address is the number of the device. The keys are test keys. `2:press` is button 2, `both:` both buttons at once.
`tx_power`, `major` and so on: the names of `include/ble_props.h`. Packets of one device carry different values: the table has all of them.

<!-- table -->
| # | Name | Address | fmt | Key | Values | `press` | |
|---|---|---|---|---|---|---|---|
| 1 | BT Climate | `C0:DE:B7:00:00:01` | bthome |  | battery 87, temperature 21.5, humidity 45.5, voltage 2.95 |  |  |
| 2 | BT Air | `C0:DE:B7:00:00:02` | bthome |  | pressure 1013.25, illuminance 1234.56, dew_point 9.27, pm25 12, pm10 34, co2 650, tvoc 307, moisture 30.74 |  |  |
| 3 | BT Energy | `C0:DE:B7:00:00:03` | bthome |  | energy 1346.067, power 230.5, current 1.5, voltage 230.1, gas 846.067 |  |  |
| 4 | BT Water | `C0:DE:B7:00:00:04` | bthome |  | volume 34.7, volume_flow_rate 1.25, water 19551.88, volume_storage 500.25 |  |  |
| 5 | BT Movement | `C0:DE:B7:00:00:05` | bthome |  | rotation -30.7, distance 7.8, duration 13.39, speed 2.12, acceleration 3.123, gyroscope 22.151 |  |  |
| 6 | BT Misc | `C0:DE:B7:00:00:06` | bthome |  | weight 80.3, uv_index 5, conductivity 1000, direction 300.15, precipitation 12.5, channel 1, rotational_speed 3500, light_level 2, settings_revision 3, frequency 50.02, progress 65 |  |  |
| 7 | BT Count | `C0:DE:B7:00:00:07` | bthome |  | count 96 |  |  |
| 8 | BT Factors | `C0:DE:B7:00:00:08` | bthome |  | temperature 21, humidity 45, moisture 35 |  |  |
| 9 | BT Negative | `C0:DE:B7:00:00:09` | bthome |  | temperature -12.34, dew_point -20.5, count -365690134, power -12.78, current -5.63 |  |  |
| 10 | BT Triple | `C0:DE:B7:00:00:10` | bthome |  | temperature 25.06, temperature_2 25.11, temperature_3 22.55, humidity 63.27, humidity_2 60.71, battery 93 |  | several values of one property |
| 11 | BT Binary A | `C0:DE:B7:00:00:11` | bthome |  | generic true, power_on false, opening true, battery_low true, battery_charging false, carbon_monoxide true, cold false, connectivity true, door false, garage_door true, gas_detected false, heat true, light false, unlocked true |  |  |
| 12 | BT Binary B | `C0:DE:B7:00:00:12` | bthome |  | water_leak false, motion true, moving false, occupancy true, plug false, presence true, problem false, running true, safety false, smoke true, sound false, tamper true, vibration false, window true |  |  |
| 13 | BT Button | `C0:DE:B7:00:00:13` | bthome |  | battery 87 | press, double_press, triple_press, long_press, long_double_press, long_triple_press, hold_press, hold_release, 2:press, 2:double_press, 2:triple_press, 2:long_press, 2:long_double_press, 2:long_triple_press, 2:hold_press, 2:hold_release | 2 buttons |
| 14 | BT Dimmer | `C0:DE:B7:00:00:14` | bthome |  | battery 87 | rotate_left, rotate_right, off, on, toggle, step_up, step_down | no packet id; steps 3, 5, 5, 5 |
| 15 | BT Text | `C0:DE:B7:00:00:15` | bthome |  | text Hello World! |  |  |
| 16 | BT Raw | `C0:DE:B7:00:00:16` | bthome |  | raw deadbeef, firmware 6.1.0 |  |  |
| 17 | BT Time | `C0:DE:B7:00:00:17` | bthome |  | device_type_id 1, timestamp 2023-05-14T19:41:17Z, firmware 4.2.1.0 |  |  |
| 18 | BT With MAC | `C0:DE:B7:00:00:18` | bthome |  | battery 87, temperature 21.5 |  | device info 0x42 |
| 19 | BT Enc Climate | `C0:DE:B7:00:00:19` | bthome | `00112233445566778899aabbccddee19` | battery 87, temperature 21.5, humidity 45.5, voltage 2.95 |  |  |
| 20 | BT Enc Button | `C0:DE:B7:00:00:20` | bthome | `00112233445566778899aabbccddee20` | battery 87 | press, double_press, triple_press, long_press, long_double_press, long_triple_press, hold_press, hold_release, 2:press, 2:double_press, 2:triple_press, 2:long_press, 2:long_double_press, 2:long_triple_press, 2:hold_press, 2:hold_release | 2 buttons |
| 21 | BT Enc Window | `C0:DE:B7:00:00:21` | bthome | `00112233445566778899aabbccddee21` | battery 87, window true, rotation 12.5 |  |  |
| 22 | BT1 Climate | `C0:DE:B7:00:00:22` | bthome1 |  | battery 87, temperature 21.5, humidity 45.5 |  |  |
| 23 | BT1 Enc Climate | `C0:DE:B7:00:00:23` | bthome1 | `00112233445566778899aabbccddee23` | temperature 21.5, humidity 45.5 |  |  |
| 24 | MI LYWSDCGQ | `C0:DE:B7:00:00:24` | mibeacon |  | temperature 22.8, humidity 45.6, battery 87 |  |  |
| 25 | MI HHCCJCY01 | `C0:DE:B7:00:00:25` | mibeacon |  | temperature -5.4, illuminance 1234, moisture 64, conductivity 599 |  |  |
| 26 | MI JQJCY01YM | `C0:DE:B7:00:00:26` | mibeacon |  | formaldehyde 0.12, temperature 23.1, humidity 41.5, battery 77 |  |  |
| 27 | MI WX08ZM | `C0:DE:B7:00:00:27` | mibeacon |  | consumable 65, power_on true |  |  |
| 28 | MI YEE-RC | `C0:DE:B7:00:00:28` | mibeacon |  | battery 87 | press, double_press, long_press, 3:press, 3:double_press, 3:long_press | buttons 1 and 3 |
| 29 | MI YLKG08YL | `C0:DE:B7:00:00:29` | mibeacon | `00112233445566778899aabb` | battery 87 | press, long_press, rotate_left, rotate_right | v3, 12 byte key; steps 1, 5, 2, 3 |
| 30 | MI MUE4094RT | `C0:DE:B7:00:00:30` | mibeacon |  | battery 87 | motion | motion without "off": must clear itself after 120 s |
| 31 | MI MJYD02YLA | `C0:DE:B7:00:00:31` | mibeacon | `00112233445566778899aabbccddee31` | battery 87, light false | motion, no_motion |  |
| 32 | MI MCCGQ02HL | `C0:DE:B7:00:00:32` | mibeacon | `00112233445566778899aabbccddee32` | battery 87 | open, close |  |
| 33 | MI LYWSD03MMC | `C0:DE:B7:00:00:33` | mibeacon | `00112233445566778899aabbccddee33` | temperature 22.6, humidity 46.7, battery 87 |  |  |
| 34 | MI LYWSD02MMC | `C0:DE:B7:00:00:34` | mibeacon | `00112233445566778899aabbccddee34` | temperature -21.25, humidity 48.5, battery 87 |  | float values |
| 35 | MI MMC-W505 | `C0:DE:B7:00:00:35` | mibeacon |  | temperature 36.45, battery 93 |  | body thermometer |
| 36 | MI SJWS01LM | `C0:DE:B7:00:00:36` | mibeacon | `00112233445566778899aabbccddee36` | water_leak true, battery_low false |  |  |
| 37 | MI JTYJGD03MI | `C0:DE:B7:00:00:37` | mibeacon | `00112233445566778899aabbccddee37` | smoke false, battery 87 | press |  |
| 38 | MI XMWXKG01YL | `C0:DE:B7:00:00:38` | mibeacon | `00112233445566778899aabbccddee38` | battery 87 | press, 2:press, both:press, double_press, 2:double_press, both:double_press, long_press, 2:long_press, both:long_press | 2 buttons |
| 39 | MI Scale S400 | `C0:DE:B7:00:00:39` | mibeacon | `00112233445566778899aabbccddee39` | weight 74.7, impedance 512 |  |  |
| 40 | MI ES3 | `C0:DE:B7:00:00:40` | mibeacon | `00112233445566778899aabbccddee40` | occupancy true, illuminance 173 |  |  |
| 41 | MI Unknown | `C0:DE:B7:00:00:41` | mibeacon |  | co2 800, battery 87 | open, close | product id without a model |
| 42 | ATC1441 | `C0:DE:B7:00:00:42` | atc |  | temperature -10.5, humidity 42, battery 87, voltage 2.97 |  |  |
| 43 | PVVX | `C0:DE:B7:00:00:43` | pvvx |  | temperature 21.57, humidity 44.96, voltage 2.807, battery 67 |  |  |
| 44 | ATC1441 Enc | `C0:DE:B7:00:00:44` | atc | `00112233445566778899aabbccddee44` | temperature 21.5, humidity 45.5, battery 87 |  |  |
| 45 | PVVX Enc | `C0:DE:B7:00:00:45` | pvvx | `00112233445566778899aabbccddee45` | temperature 23.45, humidity 41.73, battery 61 |  |  |
| 46 | Scale 1 | `C0:DE:B7:00:00:46` | scale |  | weight 86.55 | lb, jin, measuring, removed | `measuring` and `removed` must not change the weight |
| 47 | Scale 2 | `C0:DE:B7:00:00:47` | scale2 |  | impedance 500, weight 70 | weight_only, measuring, removed | `body_fat` 20.3 with the body data 180 cm, male, 1986 (in 2026) |
| 48 | iBeacon | `C0:DE:B7:00:00:48` | ibeacon |  | major 1, minor 2, tx_power -59, uuid fda50693-a4e2-4fb1-afcf-c6eb07647825 |  | `distance` from the signal |
| 49 | Eddystone | `C0:DE:B7:00:00:49` | eddystone |  | tx_power -18, uuid 00112233445566778899-aabbccddeeff, url https://bthome.edu, voltage 3, temperature 16.5, adv_count 15, uptime 491.9 |  | UID, URL and TLM in turn |
| 50 | iTAG | `C0:DE:B7:00:00:50` | itag |  |  |  | presence only |
| 51 | Std Services | `C0:DE:B7:00:00:51` | std |  | battery 95, temperature 21.5, humidity 40 |  |  |
| 52 | Espruino | `C0:DE:B7:00:00:52` | espruino |  | temperature 21.5, humidity 48, battery 90 |  |  |
| 53 | Plain Name | `C0:DE:B7:00:00:53` | generic |  |  |  | nothing to decode, presence only |
<!-- end -->
