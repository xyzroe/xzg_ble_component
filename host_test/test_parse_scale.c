// Mi scales. M = tests of custom-components/ble_monitor (MIT), B = tests of avaksru/ble2homed (MIT); the others are made up for this test
#include <math.h>
#include "parse_test.h"

// Body fat of a scale2 packet with 200 * kg and the impedance
static double fat(double kg, int ohm, int height, bool male, int born, int year)
{
    const uint16_t w = lround(kg * 200);
    const uint8_t b[] = {16, 0x16, 0x1B, 0x18, 2, 0x26, 0xE8, 7, 12, 5, 10, 30, 0, ohm & 0xFF, ohm >> 8, w & 0xFF, w >> 8};
    const ble_body_t body = {.height = height, .male = male, .born = born};
    const ble_in_t in = {.body = &body, .year = year};
    ble_decoded_t r;
    ble_decode(b, sizeof(b), &in, &r);
    t_count++;
    for (int i = 0; i < r.n; i++)
        if (r.v[i].prop == BLE_P_BODY_FAT) return r.v[i].raw / 10.0;
    return -1;
}
#define FAT(want, ...) do { const double f = fat(__VA_ARGS__); if (fabs(f - (want)) > 0.051) { t_fail++; printf("line %d: %.1f, want %.1f\n", __LINE__, f, (double)(want)); } } while (0)

int main(void)
{
    // 181D
    CHECK("02010603021d18 09ff5701c8478cc09589 0d161d18 229e43e507040b101301", "scale 0 {\"weight\":86.55}"); // M
    CHECK("0d161d18 22c454b20702180d131e", "scale 0 {\"weight\":108.5}");                                    // B
    CHECK("0d161d18 a22044b20701010a1a15", "scale 0 {}"); // M, stepped off
    CHECK("0d161d18 821400e507040b101708", "scale 0 {}"); // M, stepped off
    CHECK("0d161d18 02fc53b20702180d131a", "scale 0 {}"); // B, still measuring (ble2homed shows it)
    CHECK("0d161d18 23204eb20702180d131a", "scale 0 {\"weight\":90.72}"); // 200 lb
    CHECK("0d161d18 32204eb20702180d131a", "scale 0 {\"weight\":100}");   // 200 jin
    CHECK("0d161d18 220000b20702180d131a", "scale 0 {}");
    CHECK("06161d18 016400", "- 0 {}");
    // 181B
    CHECK("02010603021b18 10161b18 0226b20705040f0201ac018642", "scale2 0 {\"weight\":85.15,\"impedance\":428}"); // M
    CHECK("02010603021b18 10161b18 0226b2070103131a15e601604a", "scale2 0 {\"weight\":95.2,\"impedance\":486}");  // M
    CHECK("02010603021b18 10161b18 0204b2070103131a130000ac49", "scale2 0 {}"); // M, still measuring
    CHECK("02010603021b18 10161b18 02a6b2070103131a15e601604a", "scale2 0 {}"); // M, stepped off
    CHECK("10161b18 0224b2070109070c210000f032", "scale2 0 {\"weight\":65.2}");                      // B
    CHECK("10161b18 0226b2070109070b3107027c33", "scale2 0 {\"weight\":65.9,\"impedance\":519}");    // B
    CHECK("10161b18 0422e8070c050a1e00ffffb036", "scale2 0 {\"weight\":70}");                        // B
    CHECK("10161b18 0320e8070c050a1e000000483c", "scale2 0 {\"weight\":70}");                        // B, 154.32 lb
    CHECK("10161b18 0222e8070c050a1e00f4010000", "scale2 0 {}");                                     // B
    CHECK("0f161b18 0222e8070c050a1e000000b0", "- 0 {}");                                            // B, 12 bytes
    const ble_body_t body = {.height = 180, .male = 1, .born = 1986};
    CHECK_IN("10161b18 0226e8070c050a1e00f401b036", ((ble_in_t){.body = &body, .year = 2026}), "scale2 0 {\"weight\":70,\"impedance\":500,\"body_fat\":20.3}");
    CHECK_IN("10161b18 0226e8070c050a1e00f401b036", ((ble_in_t){.body = &body}), "scale2 0 {\"weight\":70,\"impedance\":500}"); // no clock
    // Formula of Deurenberg 1991 as printed in its abstract (PubMed 2010255), calculated by hand: height in m, sex 1 = man
    // man 40:   FFM = 3400 * 1.8^2 / 500 + 15.34 * 1.8 + 0.273 * 70 - 0.127 * 40 + 4.56 - 12.44 = 55.794 kg
    FAT(20.3, 70, 500, 180, true, 1986, 2026);
    // woman 30: FFM = 3400 * 1.65^2 / 600 + 15.34 * 1.65 + 0.273 * 60 - 0.127 * 30 - 12.44 = 40.8685 kg
    FAT(31.9, 60, 600, 165, false, 1996, 2026);
    // boy 12:   FFM = 4060 * 1.5^2 / 650 + 0.360 * 42 + 5.58 * 1.5 + 0.56 - 6.48 = 31.6238 kg
    FAT(24.7, 42, 650, 150, true, 2014, 2026);
    // The other published formula of the same group, from the body mass index (Br J Nutr 1991;65:105-14): 1.20 BMI + 0.23 age - 10.8 sex - 5.4.
    // Both predict the same people, so with a usual impedance they are near each other
    static const struct { double kg; int ohm, h, male, age; } P[] = {{70, 500, 180, 1, 40}, {85, 450, 178, 1, 50}, {60, 600, 165, 0, 30}, {75, 550, 168, 0, 55}};
    for (int i = 0; i < 4; i++)
    {
        const double m = P[i].h / 100.0, bmi = 1.2 * P[i].kg / (m * m) + 0.23 * P[i].age - 10.8 * P[i].male - 5.4;
        const double f = fat(P[i].kg, P[i].ohm, P[i].h, P[i].male, 2026 - P[i].age, 2026);
        if (fabs(f - bmi) > 5) t_fail++, printf("%d: %.1f, by the body mass index %.1f\n", i, f, bmi);
    }
    // Not possible
    FAT(-1, 70, 500, 0, true, 1986, 2026);
    FAT(-1, 70, 500, 180, true, 0, 2026);
    FAT(-1, 70, 500, 180, true, 2024, 2026);
    FAT(-1, 70, 500, 180, true, 2030, 2026);
    FAT(-1, 40, 100, 200, true, 1986, 2026); // less than nothing
    return done("scale");
}
