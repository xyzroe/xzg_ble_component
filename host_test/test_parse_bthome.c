// BTHome v2, v1 and encryption. Vectors: tests of https://github.com/Bluetooth-Devices/bthome-ble (MIT, (c) 2022 Ernst Klamer) and the
// examples of https://bthome.io/format/; those marked "own" were made for this file. Encrypted ones need AES-CCM: -DBLE_HAVE_CCM
#include "parse_test.h"

static char adv[160];
static const char *sd(const char *uuid, const char *data) // service data as an advertisement
{
    uint8_t b[64];
    snprintf(adv, sizeof(adv), "020106 %02x16%s%s", (unsigned)(3 + hex(data, b, sizeof(b))), uuid, data);
    return adv;
}
#define V2(data, want) CHECK(sd("d2fc", data), "bthome 0 " want)
#define V1(data, want) CHECK(sd("1c18", data), "bthome1 0 " want)

static ble_decoded_t dec(const char *a, const char *mac, const char *key)
{
    uint8_t b[64], k[16];
    ble_in_t in = {.rssi = -60};
    ble_decoded_t r;
    hex(mac, in.mac, 6);
    if (key) { hex(key, k, 16); in.key = k; }
    const size_t n = hex(a, b, sizeof(b));
    assert(ble_decode(b, n, &in, &r));
    t_count++;
    return r;
}

int main(void)
{
    // every object id
    V2("4001 5d", "{\"battery\":93}");
    V2("4002 ca09 03 bf13", "{\"temperature\":25.06,\"humidity\":50.55}");
    V2("4004 138a01", "{\"pressure\":1008.83}");
    V2("4005 138a14", "{\"illuminance\":13460.67}");
    V2("4006 5e1f", "{\"weight\":80.3}");
    V2("4007 3e1d", "{\"weight\":33.96}"); // 74.86 lb
    V2("4008 ca06", "{\"dew_point\":17.38}");
    V2("4009 60", "{\"count\":96}");
    V2("400a 138a14", "{\"energy\":1346.067}");
    V2("400b 021b00", "{\"power\":69.14}");
    V2("400c 020c", "{\"voltage\":3.074}");
    V2("400d 120c 0e 021c", "{\"pm25\":3090,\"pm10\":7170}");
    V2("400f01 1001 1100", "{\"generic\":true,\"power_on\":true,\"opening\":false}");
    V2("4012 e204", "{\"co2\":1250}");
    V2("4013 3301", "{\"tvoc\":307}");
    V2("4014 020c", "{\"moisture\":30.74}");
    V2("401501 1601 1701 1801 1901 1a01 1b01 1c01", "{\"battery_low\":true,\"battery_charging\":true,\"carbon_monoxide\":true,\"cold\":true,"
       "\"connectivity\":true,\"door\":true,\"garage_door\":true,\"gas_detected\":true}"); // own, up to 2d
    V2("401d01 1e01 1f01 2001 2101 2201 2301 2401", "{\"heat\":true,\"light\":true,\"unlocked\":true,\"water_leak\":true,\"motion\":true,"
       "\"moving\":true,\"occupancy\":true,\"plug\":true}");
    V2("402501 2601 2701 2801 2901 2a01 2b01 2c01 2d01", "{\"presence\":true,\"problem\":true,\"running\":true,\"safety\":true,\"smoke\":true,"
       "\"sound\":true,\"tamper\":true,\"vibration\":true,\"window\":true}");
    V2("402e23 2f23", "{\"humidity\":35,\"moisture\":35}");
    V2("403d 0960", "{\"count\":24585}");
    V2("403e 2a2c0960", "{\"count\":1611213866}");
    V2("403f 020c", "{\"rotation\":307.4}");
    V2("4040 0c00", "{\"distance\":0.012}");
    V2("4041 4e00", "{\"distance\":7.8}");
    V2("4042 4e3400", "{\"duration\":13.39}");
    V2("4043 4e34", "{\"current\":13.39}");
    V2("4044 4e34", "{\"speed\":133.9}");
    V2("4045 1101", "{\"temperature\":27.3}");
    V2("4046 32", "{\"uv_index\":5}");
    V2("4047 8756", "{\"volume\":2215.1}");
    V2("4048 dc87", "{\"volume\":34.78}");
    V2("4049 dc87", "{\"volume_flow_rate\":34.78}");
    V2("404a 020c", "{\"voltage\":307.4}");
    V2("404b 138a14", "{\"gas\":1346.067}");
    V2("404c 41018a01", "{\"gas\":25821.505}");
    V2("404d 12138a14", "{\"energy\":344593.17}");
    V2("404e 87562a01", "{\"volume\":19551.88}");
    V2("404f 87562a01", "{\"water\":19551.88}");
    V2("4450 5d396164", "{\"timestamp\":\"2023-05-14T19:41:17Z\"}");
    V2("4451 8756", "{\"acceleration\":22.151}");
    V2("4452 8756", "{\"gyroscope\":22.151}");
    V2("4453 0c 48656c6c6f20576f726c6421", "{\"text\":\"Hello World!\"}");
    V2("4454 0c 48656c6c6f20576f726c6421", "{\"raw\":\"48656c6c6f20576f726c6421\"}");
    V2("4055 87562a01", "{\"volume_storage\":19551.88}");
    V2("4056 e803", "{\"conductivity\":1000}");
    V2("4057 ea", "{\"temperature\":-22}");
    V2("4058 ea", "{\"temperature\":-7.7}");
    V2("4059 ea", "{\"count\":-22}");
    V2("405a eaea", "{\"count\":-5398}");
    V2("405b ea0234ea", "{\"count\":-365690134}");
    V2("405c 02fbffff", "{\"power\":-12.78}");
    V2("405d 02ea", "{\"current\":-5.63}");
    V2("405e 3f75 5f 11d5", "{\"direction\":300.15,\"precipitation\":5454.5}");
    V2("4060 01", "{\"channel\":1}");
    V2("4061 ac0d", "{\"rotational_speed\":3500}");
    V2("4062 4099dfff", "{\"speed\":-2.12}");
    V2("4063 0057d0ff", "{\"acceleration\":-3.123}");
    V2("4064 02 65 03 66 8a13 67 41", "{\"light_level\":2,\"settings_revision\":3,\"frequency\":50.02,\"progress\":65}");
    V2("40f0 0100 f1 00010204", "{\"device_type_id\":1,\"firmware\":\"4.2.1.0\"}");
    V2("40f2 000106", "{\"firmware\":\"6.1.0\"}");

    // events
    V2("403a01 3a02 3a03 3a04 3a05 3a06 3a80 3a81", "{\"button\":\"press\",\"button_2\":\"double_press\",\"button_3\":\"triple_press\",\"button_4\":\"long_press\","
       "\"button_5\":\"long_double_press\",\"button_6\":\"long_triple_press\",\"button_7\":\"hold_press\",\"button_8\":\"hold_release\"}"); // own
    V2("403a01 3a00 3a03", "{\"button\":\"press\",\"button_3\":\"triple_press\"}");
    V2("403a00 3a01", "{\"button_2\":\"press\"}");
    V2("403a00", "{}");
    V2("403afe", "{\"button\":\"other\"}");
    V2("403c 0103", "{\"dimmer\":\"rotate_left\"}");
    V2("403c 02c8", "{\"dimmer\":\"rotate_right\"}");
    V2("403c 0000", "{}"); // own
    V2("403b 0000 3b 0001 3b 0002", "{\"command\":\"off\",\"command_2\":\"on\",\"command_3\":\"toggle\"}"); // own
    V2("403b 01 03 05", "{\"command\":\"step_up\"}");
    V2("403b 01 04 05 01 5d", "{\"command\":\"step_down\",\"battery\":93}"); // own: the next object follows
    V2("403b 00 7f", "{\"command\":\"other\"}");

    // several of one kind, damaged packets
    V2("4002 ca09 02 cf09 02 cf08 03 b718 03 b717 01 5d", "{\"temperature\":25.06,\"temperature_2\":25.11,\"temperature_3\":22.55,\"humidity\":63.27,\"humidity_2\":60.71,\"battery\":93}");
    V2("400001 0b000000 4a0d09 01330ce90c", "{\"power\":0,\"voltage\":231.7,\"battery\":51,\"voltage_2\":3.305}");
    V2("40002e 0164 1e01 2e34 451601", "{\"battery\":100,\"light\":true,\"humidity\":52,\"temperature\":27.8}"); // Shelly BLU H&T Display
    V2("42b2188d38c1a4 04 138a01", "{\"pressure\":1008.83}"); // with the MAC
    V2("40 01 5d fe 5d09 03 b718", "{\"battery\":93}"); // unknown id
    V2("40feca09", "{}");
    V2("4002ca0903bf", "{\"temperature\":25.06}"); // cut
    V2("4453 01 87", "{}"); // not UTF-8
    V2("403e ffffffff 01 5d", "{\"battery\":93}"); // own: more than an int32_t
    V2("40", "{}");
    CHECK(sd("d2fc", "e102000c0404138a01"), "- 0 {}"); // version 7
    CHECK(sd("d2fc", "00"), "- 0 {}");
    CHECK("020106 0416 0f18 5d 0616 d2fc 40 01 5d", "bthome 0 {\"battery\":93}"); // own: also as a standard service

    // v1
    V1("2302ca09 0303bf13", "{\"temperature\":25.06,\"humidity\":50.55}");
    V1("23025d09 0303b718 02015d", "{\"temperature\":23.97,\"humidity\":63.27,\"battery\":93}");
    V1("02000c 0404138a01", "{\"pressure\":1008.83}");
    V1("0405138a14", "{\"illuminance\":13460.67}");
    V1("4306fe70", "{\"weight\":102.24}"); // half float
    V1("4502 6666c641", "{\"temperature\":0.25}"); // own: float, 24.8 with the factor 0.01
    V1("03073e1d", "{\"weight\":33.96}");
    V1("2308ca06", "{\"dew_point\":17.38}");
    V1("020960 040a138a14", "{\"count\":96,\"energy\":1346.067}");
    V1("040b021b00 030c020c", "{\"power\":69.14,\"voltage\":3.074}");
    V1("020f01 021001 021100", "{\"generic\":true,\"power_on\":true,\"opening\":false}");
    V1("030d120c 030e021c", "{\"pm25\":3090,\"pm10\":7170}");
    V1("0312e204 03133301 0314020c", "{\"co2\":1250,\"tvoc\":307,\"moisture\":30.74}");
    V1("a5505d396164", "{\"timestamp\":\"2023-05-14T19:41:17Z\"}");
    V1("023a04", "{\"button\":\"long_press\"}");
    V1("033c0103", "{\"dimmer\":\"rotate_left\"}");
    V1("02fe01 02015d", "{\"battery\":93}"); // own: unknown id, the length is known

    // packet id, steps
    ble_decoded_t r = dec(sd("d2fc", "400009 015d"), "A4C1388D18B2", NULL);
    assert(r.counter == 9 && r.n == 1 && r.fmt == BLE_FMT_BTHOME);
    r = dec(sd("1c18", "02000c 0404138a01"), "A4C1388D18B2", NULL);
    assert(r.counter == 12);
    r = dec(sd("d2fc", "403c02c8"), "A4C1388D18B2", NULL);
    assert(r.counter == -1 && r.v[0].raw == BLE_EVENT(BLE_EV_RIGHT, 200));
    r = dec(sd("d2fc", "403b010305"), "A4C1388D18B2", NULL);
    assert(r.v[0].raw == BLE_EVENT(BLE_EV_STEP_UP, 5));

    // encrypted
#define KEY "231d39c1d7cc1ab1aee224cd096db932"
#define MAC "5448E68F80A5"
    CHECK(sd("d2fc", "41a47266c95f730011223378237214"), "bthome 1 {}"); // no key
    CHECK(sd("1e18", "fba435e4d3c312fb0011223357d90a99"), "bthome1 1 {}");
    r = dec(sd("d2fc", "41a47266c95f730011223378237214"), MAC, "814aac74c4f17b6c1581e1ab87816b99");
    assert(r.enc == BLE_ENC_BAD && !r.n && r.counter == -1);
    r = dec(sd("d2fc", "41ba0db07aeef600"), MAC, KEY); // too short
    assert(r.enc == BLE_ENC_BAD && !r.n);
#ifdef BLE_HAVE_CCM
    r = dec(sd("d2fc", "41a47266c95f730011223378237214"), MAC, KEY);
    assert(r.enc == BLE_ENC_OK && r.n == 2 && r.v[0].raw == 2506 && r.v[1].raw == 5055 && r.counter == 0x33221100);
    r = dec(sd("d2fc", "41e445f3c9962b332211006c7c4519"), MAC, KEY);
    assert(r.enc == BLE_ENC_OK && r.counter == 1122867);
    r = dec(sd("d2fc", "41ba0db07aeef6ffffffff21fd4600"), MAC, KEY);
    assert(r.enc == BLE_ENC_OK && r.counter == INT32_MAX); // 4294967295
    r = dec(sd("d2fc", "4187b90011223372b0231f"), MAC, KEY);
    assert(r.enc == BLE_ENC_OK && r.n == 1 && r.v[0].prop == BLE_P_MOTION && r.v[0].raw == 1);
    r = dec(sd("d2fc", "450aeb84467f85ba0100003188788c"), "B43522F53DA4", "90bffd73cb6b26ef58a7a8eba9232036"); // Shelly BLU Button
    assert(r.enc == BLE_ENC_OK && r.counter == 442 && r.v[r.n - 1].prop == BLE_P_BUTTON);
    r = dec(sd("1e18", "fba435e4d3c312fb0011223357d90a99"), MAC, KEY);
    assert(r.fmt == BLE_FMT_BTHOME1 && r.enc == BLE_ENC_OK && r.n == 2 && r.v[0].raw == 2506 && r.v[1].raw == 5055);
#endif
    return done("bthome");
}
