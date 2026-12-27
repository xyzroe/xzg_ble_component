// iBeacon, Eddystone, iTAG, standard services, Espruino. Vectors: tests of https://github.com/avaksru/ble2homed (MIT) and
// https://github.com/google/eddystone (Apache-2.0, frame layout); those marked "own" were made for this file
#include "parse_test.h"
#define RADIUS "1aff4c000215 FDA50693A4E24FB1AFCFC6EB07647825 "
#define RADIUS_J "\"uuid\":\"fda50693-a4e2-4fb1-afcf-c6eb07647825\""

static void js(int line, const char *json, const char *want) // JSON as manufacturer data 0590
{
    char a[160];
    size_t n = snprintf(a, sizeof(a), "%02xff9005", (unsigned)strlen(json) + 3);
    for (; *json; json++) n += snprintf(a + n, sizeof(a) - n, "%02x", (uint8_t)*json);
    check_in(line, a, (ble_in_t){.rssi = -60}, want);
}
#define JS(json, want) js(__LINE__, json, want)

int main(void)
{
    // iBeacon; the signal is -60 dBm
    CHECK(RADIUS "0001 0002 C5", "ibeacon 0 {" RADIUS_J ",\"major\":1,\"minor\":2,\"tx_power\":-59,\"distance\":1.14}");
    CHECK(RADIUS "FFFF FFFF 7F", "ibeacon 0 {" RADIUS_J ",\"major\":65535,\"minor\":65535,\"tx_power\":127}");
    CHECK("020106 1aff4c000215 00000000000000000000000000000000 1234 5678 C0",
          "ibeacon 0 {\"uuid\":\"00000000-0000-0000-0000-000000000000\",\"major\":4660,\"minor\":22136,\"tx_power\":-64,\"distance\":0.52}");
    CHECK("1cff4c000215 FDA50693A4E24FB1AFCFC6EB07647825 0001 0002 C5 DEAD", "ibeacon 0 {" RADIUS_J ",\"major\":1,\"minor\":2,\"tx_power\":-59,\"distance\":1.14}");
    CHECK("1aff4c000216 FDA50693A4E24FB1AFCFC6EB07647825 0001 0002 C5", "- 0 {}");
    CHECK("1aff4c000115 FDA50693A4E24FB1AFCFC6EB07647825 0001 0002 C5", "- 0 {}");
    CHECK_IN(RADIUS "0001 0002 C5", ((ble_in_t){.rssi = -127}), "ibeacon 0 {" RADIUS_J ",\"major\":1,\"minor\":2,\"tx_power\":-59,\"distance\":332.02}");
    CHECK_IN(RADIUS "0001 0002 C5", ((ble_in_t){.rssi = 0}), "ibeacon 0 {" RADIUS_J ",\"major\":1,\"minor\":2,\"tx_power\":-59}");

    // Eddystone
#define EDDY "020106 0303aafe "
    CHECK(EDDY "1516aafe 00 10 00112233445566778899 AABBCCDDEEFF", "eddystone 0 {\"uuid\":\"00112233445566778899-aabbccddeeff\",\"tx_power\":16}");
    CHECK(EDDY "1716aafe 00 EE 00112233445566778899 AABBCCDDEEFF 0000", "eddystone 0 {\"uuid\":\"00112233445566778899-aabbccddeeff\",\"tx_power\":-18}"); // own: with RFU
    CHECK(EDDY "1016aafe 10EE00 626C7565626572727900", "eddystone 0 {\"url\":\"http://www.blueberry.com/\",\"tx_power\":-18}");
    CHECK(EDDY "0f16aafe 10E003 616268696C6173680A", "eddystone 0 {\"url\":\"https://abhilash.net\",\"tx_power\":-32}");
    CHECK(EDDY "0e16aafe 100001 6578616D706C650B", "eddystone 0 {\"url\":\"https://www.example.info\",\"tx_power\":0}");
    CHECK(EDDY "1216aafe 10F801 6578616D706C650170616765", "eddystone 0 {\"url\":\"https://www.example.org/page\",\"tx_power\":-8}");
    CHECK(EDDY "1016aafe 10F802 6269742E6C792F616263", "eddystone 0 {\"url\":\"http://bit.ly/abc\",\"tx_power\":-8}");
    CHECK(EDDY "0516aafe 10EE", "eddystone 0 {\"tx_power\":-18}");
    CHECK(EDDY "0816aafe 10EE04 6162", "eddystone 0 {\"tx_power\":-18}"); // unknown scheme
    CHECK(EDDY "0816aafe 10EE02 6120", "eddystone 0 {\"tx_power\":-18}"); // own: a space
    CHECK(EDDY "1416aafe 10EE01 0707070707070707070707070707", "eddystone 0 {\"url\":\"https://www..com.com.com.com.com.com.com.com.co\",\"tx_power\":-18}"); // own: cut at 47
    CHECK(EDDY "1116aafe 2000 0BB8 1014 00000000 00000000", "eddystone 0 {\"voltage\":3,\"temperature\":16.08,\"adv_count\":0,\"uptime\":0}");
    CHECK(EDDY "1116aafe 2000 0BB8 FF9C 0000000F 00001337", "eddystone 0 {\"voltage\":3,\"temperature\":-0.39,\"adv_count\":15,\"uptime\":491.9}");
    CHECK(EDDY "1116aafe 2000 0000 8000 FFFFFFFF 00000001", "eddystone 0 {\"uptime\":0.1}"); // own: no battery, no sensor
    CHECK(EDDY "1516aafe 2001 0102030405060708090A0B0C 0D0E 0F10", "eddystone 0 {}"); // own: encrypted
    CHECK(EDDY "0d16aafe 30EE 0102030405060708", "eddystone 0 {\"tx_power\":-18}"); // own: EID
    CHECK(EDDY "0516aafe 40EE", "- 0 {}");

    // iTAG: by name
    CHECK("020105 0302e0ff 0909 6954414720202020", "itag 0 {}");
    CHECK("0709 695461676765", "itag 0 {}"); // own
    CHECK("0409 495441", "- 0 {}");

    // standard services, own
    CHECK("0516 6e2a 6608 0516 6f2a a00f 0416 192a 5f", "std 0 {\"temperature\":21.5,\"humidity\":40,\"battery\":95}");
    CHECK("0516 6e2a 9cff 0416 0f18 64", "std 0 {\"temperature\":-1,\"battery\":100}");
    CHECK("0516 6e2a 0080 0516 6f2a ffff 0416 0f18 ff", "- 0 {}"); // not known
    CHECK("0316 6e2a 0416 6e2a 01", "- 0 {}");

    // Espruino, own; the text as in https://www.espruino.com/Puck.js+Advertising
    JS("{\"t\":21.5,\"h\":48,\"b\":90}", "espruino 0 {\"temperature\":21.5,\"humidity\":48,\"battery\":90}");
    JS("{t:-0.055,bat:7,x:1}", "espruino 0 {\"temperature\":-0.06,\"battery\":7}");
    JS("{\"motion\":true,\"door\":0}", "espruino 0 {\"motion\":true,\"door\":false}");
    JS("{\"t\":true,\"co2\" : 612}", "espruino 0 {\"co2\":612}");
    JS("{\"n\":\"a,b}\",\"t\":3}", "espruino 0 {\"temperature\":3}");
    JS("{\"t\":1.999,\"h\":4", "espruino 0 {\"temperature\":2}"); // cut
    JS("{\"t\":1e3,\"h\":-,\"b\":.}", "- 0 {}");
    JS("{\"t\":99999999999}", "- 0 {}");
    JS("{\"text\":1,\"button\":1}", "- 0 {}");
    JS("{}", "- 0 {}");
    JS("hello", "- 0 {}");
    return done("beacon");
}
