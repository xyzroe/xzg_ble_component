// Xiaomi MiBeacon, ATC1441 and pvvx.
// Advertisements and values: M = tests of custom-components/ble_monitor (MIT), X = tests of Bluetooth-Devices/xiaomi-ble (Apache-2.0),
// B = tests of avaksru/ble2homed (MIT). The others are made up for this test.
#include "parse_test.h"

static void vec(int line, const char *mac, const char *key, const char *adv, const char *want)
{
    uint8_t k[16] = {0};
    ble_in_t in = {.rssi = -60, .year = 2026};
    hex(mac, in.mac, 6);
    if (*key) hex(key, k, 16), in.key = k;
    check_in(line, adv, in, want);
    if (!strstr(want, " 3 ")) return;
    // the same packet without and with a wrong key: known, but no values
    char w[32];
    snprintf(w, sizeof(w), "%.*s 1 {}", (int)strcspn(want, " "), want);
    in.key = NULL;
    check_in(line, adv, in, w);
    strchr(w, '1')[0] = '2';
    k[0] ^= 1;
    in.key = k;
    check_in(line, adv, in, w);
}
#define V(mac, key, adv, want) vec(__LINE__, mac, key, adv, want)

static ble_decoded_t dec(const char *mac, const char *key, const char *adv)
{
    uint8_t k[16] = {0}, b[64];
    ble_in_t in = {0};
    ble_decoded_t r;
    hex(mac, in.mac, 6);
    if (*key) hex(key, k, 16), in.key = k;
    ble_decode(b, hex(adv, b, 64), &in, &r);
    t_count++;
    return r;
}
#define EXPECT(c) do { t_count++; if (!(c)) { t_fail++; printf("line %d: %s\n", __LINE__, #c); } } while (0)

// Service data FE95 of model `dev`, one object, not encrypted
static void obj(int line, uint16_t dev, const char *o, const char *want)
{
    char a[96];
    snprintf(a, sizeof(a), "%02x 1695fe 4050 %02x%02x 01 %s", (int)(3 + 5 + strlen(o) / 2), dev & 0xFF, dev >> 8, o);
    char w[96];
    snprintf(w, sizeof(w), "mibeacon 0 {%s}", want);
    check_in(line, a, (ble_in_t){0}, w);
}
#define OBJ(dev, o, want) obj(__LINE__, dev, o, want)

int main(void)
{
    V("582d34359321", "",
      "020106151695fe5020aa01da219335342d580d1004fe004802", "mibeacon 0 {\"temperature\":25.4,\"humidity\":58.4}"); // M: LYWSDCGQ
    V("5a582d34125f", "814aac74c4f17b6c1581e1ab87816b99",
      "0201061a1695fe5858480b685f12342d585a0b1841e2aa000e00a4964fb5", "mibeacon 3 {\"humidity\":59.6}"); // M: CGG1
    V("582d34122089", "a3bfe9853dd85a620debe3620caaa351",
      "0201061a1695fe58586f0607892012342d585f176dd54f0200002fa453fa", "mibeacon 3 {\"temperature\":22.6}"); // M: CGDK2
    V("a4c138b4944c", "",
      "151695fe50305b05034c94b438c1a40d10041001ea01", "mibeacon 0 {\"temperature\":27.2,\"humidity\":49}"); // M: LYWSD03MMC
    V("a4c138565384", "a115210eed7a88e50ad52662e732a9fb",
      "020106191695fe5858e4162c84535638c1a42b6ef2e91200006c884d9e", "mibeacon 3 {\"humidity\":58}"); // M: LYWSD02MMC
    V("a4c1380283f4", "e9ea895fac7cca6d30532432a516f3a8",
      "0201061a1695fe58585b0550f4830238c1a495ef58763c26000097e2abb5", "mibeacon 3 {\"humidity\":46.7}"); // M: LYWSD03MMC_encrypted
    V("2c1165257004", "b2cf9a553d53571b5657defd582d676e",
      "020106161695fe48590312a41b776e7c96add7000000f2bf545b", "mibeacon 3 {\"humidity\":45}"); // M: XMWSDJ04MMC
    V("e25330e6d354", "",
      "020106141695fe5030e1048e54d3e63053e2011003010000", "mibeacon 0 {\"dimmer\":\"rotate_left\"}"); // M: XMMF01JQD
    V("54ef44e39cbc", "5b51a7c91cde6707c9ef18dfda143a58",
      "020106191695fe5859970966bc9ce344ef5401081205000000715ebe90", "mibeacon 3 {\"smoke\":true}"); // M: JTYJGD03MI_smoke
    V("54ef44e39cbc", "5b51a7c91cde6707c9ef18dfda143a58",
      "0201061b1695fe5859970964bc9ce344ef5422206088fd000000003a148fb3", "mibeacon 3 {\"button\":\"press\"}"); // M: JTYJGD03MI_press
    V("c47c8d6b4ff3", "",
      "020106030295fe141695fe7120980012f34f6b8d7cc40d041002c400", "mibeacon 0 {\"temperature\":19.6}"); // M: HHCCJCY01
    V("c47c8d6d593e", "",
      "020106030295fe141695fe7120bc03cd3e596d8d7cc40d0410023c01", "mibeacon 0 {\"temperature\":31.6}"); // M: GCLS002
    V("54ef44e027bc", "255e6cabb39b2eddd0de992b9fee2bf2",
      "020106191695fe5859630808bc27e044ef54f58fe704000000fc69d15c", "mibeacon 3 {\"water_leak\":true}"); // M: SJWS01LM
    V("a4c138b94c67", "33ede53321bc73c790a8daae4581f3d5",
      "020106191695fe58590f3f4a674cb938c1a4d6e57b83040000d01e0b4b", "mibeacon 3 {\"water_leak\":false}"); // M: RS1BB
    V("a4c1380fd69b", "9b4441bc2505db3c3484bae6b7631b34",
      "020106161695fe48594c3f21f4957fb405c9cf040000d8252537", "mibeacon 3 {}"); // M: PS1BB
    V("a4c138801507", "4d8f1373fb4d3bab557d0ebd1c78f8c4",
      "020106191695fe5859b5553407158038c1a4bcc732980e000066960f10", "mibeacon 3 {\"humidity\":39}"); // M: MJWSD06MMC
    V("de70e8b2390c", "",
      "0201060c1695fe4030dd032403000101", "mibeacon 0 {\"motion\":true}"); // M: MUE4094RT
    V("54ef44e0c40f", "ffd8ce9c08ae7533a79bdaf0bb755e96",
      "0201061b1695fe58598d0a170fc4e044ef547cc27a5c03a1000000790df258", "mibeacon 2 {}"); // M: RTCGQ02LM
    V("0081f9dd6fc1", "",
      "02010603020918171695fe7022db006fc16fddf9810009002005c60d630d51", "mibeacon 0 {\"battery\":81,\"temperature\":36.43}"); // M: MMC_T201_1
    V("d0241853abdb", "",
      "02010603020918151695fe702291030fdbab531824d0090a0002750d0709094d4d432d573530350000000000000000000000000000000000000000000000", "mibeacon 0 {\"temperature\":34.45}"); // M: MMC_W505
    V("e67143175b11", "",
      "020106131695fe713089043a115b174371e6091310015a", "mibeacon 0 {\"consumable\":90}"); // M: M1S_T500_consumable
    V("f82441e95074", "",
      "141695fe503053013f7450e94124f8011003000000", "mibeacon 0 {\"button\":\"press\"}"); // M: YLYK01YL
    V("f82441c5988b", "b853075158487ca39a5b5ea9",
      "181695fe5830b603d28b98c54124f8c3491476757e00000099", "mibeacon 3 {\"dimmer\":\"press\"}"); // M: YLKG07YL_press
    V("f82441c5988b", "b853075158487ca39a5b5ea9",
      "181695fe5830b603368b98c54124f88bb8f2661351000000d6", "mibeacon 3 {\"dimmer\":\"rotate_left\"}"); // M: YLKG07YL_rotate
    V("a4c13866e567", "0fdcc30fe9289254876b5ef7c11ef1f0",
      "020106191695fe585989189a67e56638c1a49dd97af3260000c8a60bd5", "mibeacon 3 {\"opening\":true}"); // M: M1SBB_4A12
    V("a4c13866e567", "0fdcc30fe9289254876b5ef7c11ef1f0",
      "020106191695fe585989187667e56638c1a4aa8902ba26000023c3bca8", "mibeacon 3 {\"opening\":true}"); // M: M1SBB
    V("a4c138058ee9", "7475a4a77584401780ffc3ee62dd353c",
      "020106191695fe5859eb2a9ee98e0538c1a4d07ad3e338000033635d10", "mibeacon 3 {\"battery\":100}"); // M: HS1BB_battery
    V("a4c138058ee9", "7475a4a77584401780ffc3ee62dd353c",
      "0201061a1695fe5859eb2ac1e98e0538c1a40759530f8d380000b77a70f8", "mibeacon 3 {\"motion\":false}"); // M: HS1BB_no_motion
    V("a4c138058ee9", "7475a4a77584401780ffc3ee62dd353c",
      "020106161695fe4859eb2ac2fce02ca0b43af2380000a2d9f05f", "mibeacon 3 {\"motion\":true,\"illuminance\":228}"); // M: HS1BB_illuminance_motion
    V("a4c138c7c376", "b26295a7a08fbac306c8706ade7f0fe4",
      "020106161695fe4859fb50d986d27e8f5313e900000030ad6da8", "mibeacon 3 {\"illuminance\":173}"); // M: ES3_illuminance
    V("a4c138c7c376", "b26295a7a08fbac306c8706ade7f0fe4",
      "020106191695fe5859fb50da76c3c738c1a4aabc4c16000000c60c1646", "mibeacon 3 {\"occupancy\":true}"); // M: ES3_occupancy
    V("a4c138a4888a", "fb352ea2139ab095877a9e2ae600c912",
      "020106191695fe5859fb50328a88a438c1a4458a85b796000048fe13ba", "mibeacon 3 {\"occupancy\":false}"); // M: ES3_data_only_motion_clear
    V("ccb5d1d6377b", "13f072b8c8469f54ac2c333ee746d771",
      "020106191695fe5859db20177b37d6d1b5cc86f2d4ce0200002b6ba459", "mibeacon 3 {\"occupancy\":false}"); // M: MJZNZ018H_bed_occupancy
    V("ccb5d1d6377b", "13f072b8c8469f54ac2c333ee746d771",
      "020106191695fe5859db20b57b37d6d1b5cceeac2cf2030000af66e6b0", "mibeacon 3 {\"button\":\"double_press\"}"); // M: MJZNZ018H_double_click
    V("ccb5d1d6377b", "13f072b8c8469f54ac2c333ee746d771",
      "020106191695fe5859db200a7b37d6d1b5cce79fcf95020000a0e4f773", "mibeacon 3 {\"battery\":76}"); // M: MJZNZ018H_battery
    V("18c23c2a690d", "c533a5ab361b0a24de4d21d1d9a3d8a1",
      "020106181695fe58598723ff0d692a3cc21876d7a70800006024e757", "mibeacon 3 {\"button\":\"press\"}"); // M: XMWXKG01LM_single_click
    V("18c23c2a690d", "c533a5ab361b0a24de4d21d1d9a3d8a1",
      "020106181695fe58598723010d692a3cc218f397dd09000079826b9d", "mibeacon 3 {\"button\":\"double_press\"}"); // M: XMWXKG01LM_double_click
    V("18c23c2a690d", "c533a5ab361b0a24de4d21d1d9a3d8a1",
      "020106181695fe58598723030d692a3cc218258824090000a360b8a1", "mibeacon 3 {\"button\":\"long_press\"}"); // M: XMWXKG01LM_long_click
    V("a4c138a5b9ad", "a74510b40386d35ae6227a7451efc76e",
      "020106181695fe5859bb3804adb9a538c1a4dc10b50400002c122fb6", "mibeacon 3 {\"button\":\"press\"}"); // M: PTX
    V("112233445566", "00112233445566778899aabbccddeeff",
      "020106191695fe5859c5642d6655443322112d9475bb270100ab9cbfa914093039303631352e72656d6f74652e7831737764", "mibeacon 3 {\"button_4\":\"press\"}"); // M: PTX_F1_Display_single_press
    V("112233445566", "00112233445566778899aabbccddeeff",
      "020106191695fe5859c56433665544332211997b546b0c01009089c35a", "mibeacon 3 {\"temperature\":25}"); // M: PTX_F1_Display_temperature
    V("112233445566", "00112233445566778899aabbccddeeff",
      "020106191695fe5859c56433665544332211d67b54550c01001d8f98bb", "mibeacon 3 {\"humidity\":39}"); // M: PTX_F1_Display_humidity
    V("dc8e952dea43", "685d647dc5e7bc9bcfcf5a1357bd2114",
      "020106161695fe485931350b64799117331ef4020000c5d2f6ac", "mibeacon 3 {\"motion\":true,\"illuminance\":51}"); // M: XMPIRO2SXS
    V("582d343b2ebf", "",
      "191695fe5020aa01a3bf2e3b342d580d1004b40095020a10013b", "mibeacon 0 {\"temperature\":18,\"humidity\":66.1,\"battery\":59}"); // X: LYWSDCGQ
    V("582d3487940c", "872ea1bb02ba9713e885cb054c537368",
      "161695fe4858594fef546f0e7450729321010038d74333", "mibeacon 3 {\"temperature\":23.8}"); // X: CGDK3
    V("a4c138b4944c", "",
      "151695fe50305b04034c94b438c1a40d10041001ea01", "mibeacon 0 {\"temperature\":27.2,\"humidity\":49}"); // X: LYWSD02
    V("a4c1380efd78", "19b1c678ab0a8bc3dc77765f059188d4",
      "161695fe4858422529202d8c7a76b756a82a0078b8224e", "mibeacon 3 {\"temperature\":26.1}"); // X: LYWSD02MMC_v2_temperature
    V("a4c1380efd78", "19b1c678ab0a8bc3dc77765f059188d4",
      "191695fe585842258878fd0e38c1a405f6538aa72a0062b1a966", "mibeacon 3 {\"humidity\":38}"); // X: LYWSD02MMC_v2_humidity
    V("a4c138b4944c", "",
      "151695fe50308703034c94b438c1a40d10041001ea01", "mibeacon 0 {\"temperature\":27.2,\"humidity\":49}"); // X: MHO_C401
    V("c47c8d6a3e7a", "",
      "151695fe71209800667a3e6a8d7cc40d071003000000", "mibeacon 0 {\"illuminance\":0}"); // X: HHCCJCY01_all_values
    V("c47c8d6a3e7a", "",
      "141695fe71209800687a3e6a8d7cc40d0910025702", "mibeacon 0 {\"conductivity\":599}"); // X: HHCCJCY01_all_values
    V("c47c8d6a3e7a", "",
      "131695fe71209800477a3e6a8d7cc40d08100140", "mibeacon 0 {\"moisture\":64}"); // X: HHCCJCY01_all_values
    V("c47c8d6a3e7a", "",
      "141695fe71209800697a3e6a8d7cc40d041002f400", "mibeacon 0 {\"temperature\":24.4}"); // X: HHCCJCY01_all_values
    V("e4aaec8121ae", "017e52d2684779298709b117c0a75a7b",
      "191695fe58588b09a3ae2181ecaae40e2c553c040000d28a500c", "mibeacon 3 {\"opening\":true}"); // X: MCCGQ02HL
    V("a4c1380a03d6", "",
      "121695fe5040d60301d6030a38c1a419100100", "mibeacon 0 {\"opening\":true}"); // X: CGH1
    V("a4c138086301", "",
      "141695fe504063080101630838c1a4011003000000", "mibeacon 0 {\"button\":\"press\"}"); // X: SJWS01LM
    V("a4c138801507", "4d8f1373fb4d3bab557d0ebd1c78f8c4",
      "161695fe4859b5553a8699bda053448f1200005b046d6a", "mibeacon 3 {\"temperature\":25.2}"); // X: MJWSD06MMC_temperature
    V("a4c138801507", "4d8f1373fb4d3bab557d0ebd1c78f8c4",
      "161695fe4859ea5b3ae4da12e2b1fbf512000042b29f50", "mibeacon 3 {\"temperature\":25.2}"); // X: MJWSD06MMC_new_hw_revision
    V("a4c13802f8f4", "",
      "151695fe5059db780df4f80238c1a40d1004eb00e701", "mibeacon 0 {\"temperature\":23.5,\"humidity\":48.7}"); // X: ESM787_temperature_humidity
    V("a4c13807f601", "",
      "141695fe5040f6070101f60738c1a40f0003640000", "mibeacon 0 {\"motion\":true,\"light\":true}"); // X: MJYD02YL
    V("a4c1380a0083", "",
      "141695fe5040830a0183000a38c1a40f0003640000", "mibeacon 0 {\"motion\":true,\"illuminance\":100}"); // X: CGPR1
    V("0081f9dd6fc1", "",
      "171695fe7022db006fc16fddf9810009002005f808f27f42", "mibeacon 0 {\"battery\":66,\"temperature\":22.96}"); // X: MMC_T201_1_error_codes
    V("0081f9dd6fc1", "",
      "171695fe7022db006fc16fddf9810009002005f07ff27f42", "mibeacon 0 {\"battery\":66}"); // X: MMC_T201_1_error_codes
    V("a4c13807bf01", "",
      "141695fe5040bf070101bf0738c1a4011003000000", "mibeacon 0 {\"button\":\"press\"}"); // X: YLAI003
    V("a4c1380dfd01", "",
      "141695fe5040fd0d0101fd0d38c1a4011003060001", "mibeacon 0 {\"button\":\"long_press\",\"button_2\":\"long_press\",\"button_3\":\"long_press\"}"); // X: K9B
    V("a4c13866e567", "0fdcc30fe9289254876b5ef7c11ef1f0",
      "191695fe585989187567e56638c1a469ddf3a1260000a24a1b45", "mibeacon 3 {\"opening\":false}"); // X: MS1BB_MI_obj4a12
    V("a4c13866e567", "",
      "121695fe505989180167e56638c1a41a4a0101", "mibeacon 0 {\"opening\":true}"); // X: MS1BB_MI_obj4a1a
    V("a4c13866e567", "0fdcc30fe9289254876b5ef7c11ef1f0",
      "191695fe585989189167e56638c1a4d6120d6d2600006fbc0cb4", "mibeacon 3 {\"button\":\"press\"}"); // X: MS1BB_MI_obj4a13
    V("dced83871273", "b93eb3787eabda352edd94b667f5d5a9",
      "191695fe585949194f73128783eddc0b34380a0200008d49ae28", "mibeacon 3 {\"button_2\":\"press\"}"); // X: XMWXKG01YL
    V("18c23c208e77", "4960bb9f8711b4ffd7df1756d11427ae",
      "1b1695fe58598d0a8c778e203cc2185a273628ec32060000c4264015", "mibeacon 3 {\"motion\":true,\"light\":true}"); // X: RTCGQ02LM_light_and_motion
    V("18c23c208e77", "4960bb9f8711b4ffd7df1756d11427ae",
      "161695fe48598d0a927953750fed0f990600005cad2c29", "mibeacon 3 {\"motion\":false}"); // X: RTCGQ02LM_timeout_motion
    V("0c4314a1411e", "0a4552cb19a639b72b8ed09bde6d5bfa",
      "161695fe485983460ddc213ce981da7ae202004441f88c", "mibeacon 3 {\"illuminance\":38}"); // X: XMOSB01XS_ILLUMINANCE
    V("d44867c4b1bd", "920ce119b34410d38251ccea54c0f915",
      "191695fe585983461fbdb1c46748d49d1efd8c040000e57e873a", "mibeacon 3 {\"occupancy\":false}"); // X: XMOSB01XS_OCCUPANCY
    V("18c23c243705", "7202a2d4201bbf82ea5bb3705657c32a",
      "181695fe58598723350537243cc218d67794020000cb2de309", "mibeacon 3 {\"button\":\"press\"}"); // X: XMWXKG01LM_press
    V("d07b6f27d729", "653b1b10e1cb35e4ac5e60fa45f3bf29",
      "1b1695fe4859044c019a80a275939010f0abc4fadc0600003d29c044", "mibeacon 3 {\"weight\":62.25}"); // X: Scale_S200_MJTZC02YM
    V("d07b6f27d729", "653b1b10e1cb35e4ac5e60fa45f3bf29",
      "0e1695fe1059044c0129d7276f7bd0", "mibeacon 0 {}"); // X: Scale_S200_MJTZC02YM
    V("d07b6f391fbc", "20de8dcdeec1f7f748cd481e196cfb9f",
      "1b1695fe4859364d7c3c4c1c3d12a3618cd4bc739c310000c1e68875", "mibeacon 3 {\"weight\":103.4}"); // X: Scale_S200_MJTZC02YM_ms112
    V("d07b6f391fbc", "20de8dcdeec1f7f748cd481e196cfb9f",
      "0e1695fe105b364d7cbc1f396f7bd0", "mibeacon 0 {}"); // X: Scale_S200_MJTZC02YM_ms112
    V("8cd0b2f6beef", "0728974d657a4b60964c1b1677f35f7c",
      "1b1695fe4859d53b0abc078ff2348c844138e930220000009e538599", "mibeacon 3 {\"weight\":69.9,\"impedance\":543}"); // X: Scale_S400_MJTZC01YM
    V("8cd0b2f6beef", "0728974d657a4b60964c1b1677f35f7c",
      "1b1695fe4859d53b0bd6ef0b25db72785e7e2f46d6000000d8642df6", "mibeacon 3 {}"); // X: Scale_S400_MJTZC01YM_packet_2
    V("d07b6ff6beef", "5b3c8a1e9d2f47c6b0a4e8d1c7f29a63",
      "1b1695fe4859054b12a3bc6db82994e10dd162d0340000005e55f7e5", "mibeacon 3 {}"); // X: Scale_S400_Pro_MJTZC03YM_packet_2
    V("08b95f206e11", "59ba8eef0f5351bb09d6896762d5afa5",
      "191695fe5859685952116e205fb9083026548d020000ce31cfc3", "mibeacon 3 {\"button\":\"press\"}"); // X: XMWS01XS_press
    V("04ae4767c67c", "02d2900363ef629c736a4549677acbee",
      "1b1695fe4859d53b71530438b5894b242c209908da000000479ecda3", "mibeacon 3 {\"weight\":74.7}"); // X: Scale_S400_MJTZC01YM_socks
    V("04ae4767c67c", "02d2900363ef629c736a4549677acbee",
      "1b1695fe4859d53b72036c6794355a19dbc864bfb3000000e4151dc8", "mibeacon 3 {}"); // X: Scale_S400_MJTZC01YM_reset
    V("246477aabbcc", "00112233445566778899aabbccddeeff",
      "1b1695fe4859988c0a079d735b08be0c5e9766c18b0000005f225b2d", "mibeacon 3 {\"weight\":70.5,\"impedance\":512}"); // X: Scale_4_Pro_MJTZC05YM
    V("246477aabbcc", "00112233445566778899aabbccddeeff",
      "1b1695fe4859988c0b98226f5e11499af5d4dffd0d000000a7d564c2", "mibeacon 3 {}"); // X: Scale_4_Pro_MJTZC05YM_packet_2
    V("08b95f206e11", "59ba8eef0f5351bb09d6896762d5afa5",
      "191695fe5859685951116e205fb908d91bd58502000007cca849", "mibeacon 3 {\"button\":\"double_press\"}"); // X: XMWS01XS_double_press
    V("08b95f206e11", "59ba8eef0f5351bb09d6896762d5afa5",
      "191695fe5859685953116e205fb908f3785181020000eac183f4", "mibeacon 3 {\"button\":\"long_press\"}"); // X: XMWS01XS_long_press
    V("a4c138a1fee6", "8bdff7d0f70fa7f5c68f42157b5fd65b",
      "181695fe58590b52b4e6fea138c1a4308fa80900000de1ebdb", "mibeacon 3 {\"button\":\"press\"}"); // X: KS2_button_press
    V("a4c138a1fee6", "8bdff7d0f70fa7f5c68f42157b5fd65b",
      "161695fe48590b52b3c1b85c50f35c570900004a9ed6b8", "mibeacon 3 {\"temperature\":26.2}"); // X: KS2_temperature
    V("a4c138a1fee6", "8bdff7d0f70fa7f5c68f42157b5fd65b",
      "191695fe58590b526ce6fea138c1a4430540670b00004c4445f1", "mibeacon 3 {\"humidity\":71}"); // X: KS2_humidity
    V("18c23c243705", "7202a2d4201bbf82ea5bb3705657c32a",
      "191695fe5859101c350537243cc218307188e7020000e451dce9", "mibeacon 3 {\"button\":\"press\"}"); // X: K9BB_1BTN_press
    V("18c23c243705", "7202a2d4201bbf82ea5bb3705657c32a",
      "191695fe5859101c350537243cc2183aaf340e030000ad839b0b", "mibeacon 3 {\"button\":\"long_press\"}"); // X: K9BB_1BTN_long_press
    V("18c23c243705", "7202a2d4201bbf82ea5bb3705657c32a",
      "191695fe5859101c350537243cc218747156700400004f1a7bda", "mibeacon 3 {\"button\":\"double_press\"}"); // X: K9BB_1BTN_double_press
    V("a4c138156801", "",
      "141695fe504068150101681538c1a4011003000000", "mibeacon 0 {\"button\":\"press\"}"); // X: K9B_1
    V("a4c138156901", "",
      "141695fe504069150101691538c1a4011003020000", "mibeacon 0 {\"button\":\"press\",\"button_2\":\"press\"}"); // X: K9B_2

    // B: ble2homed, snapshot_xiaomi_test.go
    CHECK("10 1695fe 6020aa011b01 0d1004e400c801", "mibeacon 0 {\"temperature\":22.8,\"humidity\":45.6}");
    CHECK("16 1695fe 4020aa011d 041002e400 0a100164 061002c801", "mibeacon 0 {\"temperature\":22.8,\"battery\":100,\"humidity\":45.6}");
    CHECK("0d 1695fe 4020aa011f 041002f4fe", "mibeacon 0 {\"temperature\":-26.8}");
    CHECK("11 1695fe 4020aa0123 341202beef 0a100164", "mibeacon 0 {\"battery\":100}");
    CHECK("12 1695fe 4020aa0124 0a100164 0d1004e400c8", "mibeacon 0 {\"battery\":100}");
    CHECK("0b 1695fe 4020aa012f 041000", "mibeacon 0 {}");
    CHECK("08 1695fe 0020aa0127", "mibeacon 0 {}");
    V("d901d0717b13", "", "15 1695fe 7022910321 137b71d001d9 09 0a0002680e 07", "mibeacon 0 {\"temperature\":36.88}");
    V("d901d0717b13", "", "15 1695fe 7022910304 137b71d001d9 09 0a00020000 01", "mibeacon 0 {}"); // at rest
    // MAC of another device, mesh, version 1, cut off
    V("d901d0717b14", "", "15 1695fe 7022910321 137b71d001d9 09 0a0002680e 07", "- 0 {}");
    CHECK("0c 1695fe c020aa0121 0a100164", "- 0 {}");
    CHECK("0c 1695fe 4010aa0121 0a100164", "- 0 {}");
    CHECK("07 1695fe 4020aa01", "- 0 {}");
    CHECK("08 1695fe 5020aa0121", "- 0 {}");
    // Objects without a packet in the tests of the sources
    OBJ(0x0000, "051002015a", "\"power_on\":true,\"temperature\":90");
    OBJ(0x02DF, "1010020c00", "\"formaldehyde\":0.12");
    OBJ(0x0000, "0710032c0100", "\"illuminance\":300");
    OBJ(0x0000, "12100101", "\"power_on\":true");
    OBJ(0x0000, "18100100", "\"light\":false");
    OBJ(0x07F6, "17100400000000", "\"motion\":true");
    OBJ(0x07F6, "17100478000000", "\"motion\":false");
    OBJ(0x07F6, "0f0003010000", "\"motion\":true,\"light\":false");
    OBJ(0x0000, "19100101", "\"opening\":false");
    OBJ(0x0000, "19100102", "\"opening\":true");
    OBJ(0x0000, "19100103", "");
    OBJ(0x0000, "191001ff", "");
    OBJ(0x0000, "07000104", "\"door\":true");
    OBJ(0x0000, "0148040000c07f", ""); // NaN
    OBJ(0x0000, "0148040000a8c1", "\"temperature\":-21");
    OBJ(0x0000, "1848021e00", "\"motion\":true");
    OBJ(0x0000, "1d60022c01", "\"co2\":300");
    OBJ(0x0000, "3c480101", "\"occupancy\":true");
    OBJ(0x0000, "014e0101", "\"battery_low\":true");
    OBJ(0x20DB, "164e0101", "\"occupancy\":true");
    OBJ(0x20DB, "165a0102", "\"occupancy\":false");
    OBJ(0x20DB, "165a0103", "\"button\":\"double_press\"");
    // Buttons
    OBJ(0x0153, "011003020002", "\"button_3\":\"long_press\"");
    OBJ(0x0153, "011003010001", "\"button_2\":\"double_press\"");
    OBJ(0x0A8D, "011003000006", "\"button\":\"long_press\"");
    OBJ(0x1569, "011003020002", "\"button\":\"double_press\",\"button_2\":\"double_press\"");
    OBJ(0x0DFD, "011003040000", "\"button_2\":\"press\",\"button_3\":\"press\"");
    OBJ(0x0DFD, "011003090000", "");
    OBJ(0x1949, "0d4e0103", "\"button\":\"double_press\",\"button_2\":\"double_press\"");
    OBJ(0x3A61, "0e560104", "\"button_4\":\"long_press\"");
    OBJ(0x38BB, "0c4a00", "\"button\":\"press\"");
    OBJ(0x3A61, "0c560100", "");
    OBJ(0x04E1, "011003000000", "\"dimmer\":\"rotate_right\"");

    // Steps, counter, time without "off", model
    ble_decoded_t r = dec("f82441c5988b", "b853075158487ca39a5b5ea9", "181695fe5830b603368b98c54124f88bb8f2661351000000d6"); // M
    EXPECT(r.n == 1 && r.v[0].raw == BLE_EVENT(BLE_EV_LEFT, 1) && r.counter == 0x36 && !strcmp(r.model, "YLKG08YL"));
    r = dec("000000000000", "", "0e 1695fe 4030b60301 011003000304");
    EXPECT(r.n == 1 && r.v[0].raw == BLE_EVENT(BLE_EV_RIGHT, 3));
    r = dec("000000000000", "", "0e 1695fe 4030b60301 011003fe0004"); // turned while pressed
    EXPECT(r.n == 1 && r.v[0].raw == BLE_EVENT(BLE_EV_LEFT, 2));
    r = dec("000000000000", "", "0e 1695fe 4030b60301 011003010503");
    EXPECT(r.n == 1 && r.v[0].raw == BLE_EVENT(BLE_EV_LONG, 5));
    r = dec("de70e8b2390c", "", "0c1695fe4030dd032403000101");
    EXPECT(r.off_s == 120 && r.counter == 0x24 && !strcmp(r.model, "MUE4094RT"));
    r = dec("a4c138058ee9", "7475a4a77584401780ffc3ee62dd353c", "1a1695fe5859eb2ac1e98e0538c1a40759530f8d380000b77a70f8"); // X, no motion
    EXPECT(r.off_s == 0 && r.counter == 0x38C1);
    // The 17 names of #252, and a model nobody knows
    static const struct { uint16_t id; const char *name; } M[] = {
        {0x005D, "HHCCPOT002"}, {0x0098, "HHCCJCY01"}, {0x01D8, "Stratos"}, {0x0153, "YEE-RC"}, {0x02DF, "JQJCY01YM"}, {0x03B6, "YLKG08YL"},
        {0x03BC, "GCLS002"}, {0x040A, "WX08ZM"}, {0x045B, "LYWSD02"}, {0x055B, "LYWSD03MMC"}, {0x0576, "CGD1"}, {0x0347, "CGG1"},
        {0x01AA, "LYWSDCGQ"}, {0x03DD, "MUE4094RT"}, {0x07F6, "MJYD02YLA"}, {0x0387, "MHOC401"}, {0x0391, "MMC-W505"}, {0xFFFF, NULL}};
    for (size_t i = 0; i < sizeof(M) / sizeof(M[0]); i++)
    {
        char a[32];
        snprintf(a, sizeof(a), "081695fe0050%02x%02x01", M[i].id & 0xFF, M[i].id >> 8);
        r = dec("000000000000", "", a);
        EXPECT(r.fmt == BLE_FMT_MIBEACON && (M[i].name ? r.model && !strcmp(r.model, M[i].name) : !r.model));
    }

    // ATC1441, pvvx
    V("a4c1380283f4", "", "10 161a18 a4c1380283f400a22f5f0bf819", "atc 0 {\"temperature\":16.2,\"humidity\":47,\"battery\":95,\"voltage\":3.064}"); // M
    V("a4c138bc7c4e", "", "10 161a18 a4c138bc7c4e0102284f0b6720", "atc 0 {\"temperature\":25.8,\"humidity\":40,\"battery\":79,\"voltage\":2.919}"); // M
    V("a4c138112233", "", "10 161a18 a4c138112233ff9c2a640b9a01", "atc 0 {\"temperature\":-10,\"humidity\":42,\"battery\":100,\"voltage\":2.97}"); // B
    V("a4c1380283f4", "", "12 161a18 f4830238c1a4a9066911b60b58f70d", "pvvx 0 {\"temperature\":17.05,\"humidity\":44.57,\"battery\":88,\"voltage\":2.998}"); // M
    V("a4c1388d18b2", "", "020106 12 161a18 b2188d38c1a42b089011f70a43200f", "pvvx 0 {\"temperature\":20.91,\"humidity\":44.96,\"battery\":67,\"voltage\":2.807}"); // M
    V("a4c13863378b", "", "020106 12 161a18 8b376338c1a4ce0913107f0b521204", "pvvx 0 {\"temperature\":25.1,\"humidity\":41.15,\"battery\":82,\"voltage\":2.943}"); // M
    V("a4c138112233", "", "12 161a18 332211 38c1a40cfc2c01b00b500200", "pvvx 0 {\"temperature\":-10.12,\"humidity\":3,\"battery\":80,\"voltage\":2.992}"); // B, MAC in the order of the README
    V("a4c1388d18b2", "b9ea895fac7eea6d30532432a516f3a3", "0e 161a18 11d603fbfa7b6dfb1e26fd", "pvvx 3 {\"temperature\":23.45,\"humidity\":41.73,\"battery\":61}"); // M
    V("a4c138112233", "", "0f 161a18 a4c13811223300ff32640bbd", "- 0 {}");     // 12 bytes
    V("a4c138112233", "", "11 161a18 332211 38c1a46c08ba17d10b5701", "- 0 {}"); // 14 bytes
    V("a4c138112234", "", "10 161a18 a4c13811223300ff32640bbd00", "- 0 {}");   // another MAC
    r = dec("a4c1388d18b2", "", "0e 161a18 11d603fbfa7b6dfb1e26fd");
    EXPECT(r.counter == 0x11 && r.enc == BLE_ENC_NEED);

    // Any bytes, also behind a valid head
    static const uint8_t HEAD[][8] = {{0x95, 0xFE, 0x48, 0x58, 0x5B, 0x05}, {0x95, 0xFE, 0x48, 0x30, 0xB6, 0x03}, {0x95, 0xFE, 0x60, 0x50, 0xFD, 0x0D}, {0x1A, 0x18}, {0x1D, 0x18}, {0x1B, 0x18}};
    static const uint8_t HEAD_LEN[] = {6, 6, 6, 2, 2, 2};
    const uint8_t key[16] = {1};
    srand(1);
    for (int i = 0; i < 200000; i++)
    {
        const size_t n = 2 + rand() % 30, h = rand() % 6;
        uint8_t *b = malloc(n);
        b[0] = n - 1;
        b[1] = 0x16;
        for (size_t k = 2; k < n; k++) b[k] = k - 2 < HEAD_LEN[h] ? HEAD[h][k - 2] : rand() % 4 ? rand() : rand() % 16;
        ble_in_t in = {.key = i & 1 ? key : NULL, .year = 2026};
        ble_decode(b, n, &in, &r);
        assert(r.n <= BLE_VALUES_MAX);
        for (int k = 0; k < r.n; k++) assert(ble_prop(r.v[k].prop) && r.v[k].inst);
        free(b);
    }
    return done("xiaomi");
}
