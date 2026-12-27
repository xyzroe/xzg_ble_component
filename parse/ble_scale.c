// Mi scales. Layouts: ble2homed (MIT), custom-components/ble_monitor (MIT)
#include <math.h>
#include "ble_parse.h"

enum { STABLE = 0x20, REMOVED = 0x80 };

static int32_t weight(ble_decoded_t *o, uint16_t w, bool lb) // 0.01 lb; else 0.005 kg = 0.01 jin. Back: 0.01 kg
{
    const int32_t raw = lb ? (int32_t)((w * 4536u + 5000) / 10000) : (w + 1) / 2;
    if (raw) ble_put(o, BLE_P_WEIGHT, raw);
    return raw;
}

// Fat free mass from impedance: P. Deurenberg, K. van der Kooy, R. Leenen, J.A. Weststrate, J.C. Seidell, "Sex and age specific prediction
// formulas for estimating body composition from bioelectrical impedance: a cross-validation study", Int J Obes 1991;15:17-25 (827 people, 7-83 years).
// 0 = not possible, else 0.1 %
static int32_t body_fat(const ble_body_t *b, uint16_t year, float kg, float ohm)
{
    if (!b || !b->height || !b->born || year < b->born + 7 || year > b->born + 120) return 0;
    const float h = b->height, x = h * h / ohm;
    const int age = year - b->born;
    const float ffm = age < 16 ? 0.406f * x + 0.360f * kg + 0.0558f * h + 0.56f * b->male - 6.48f
                               : 0.340f * x + 0.1534f * h + 0.273f * kg - 0.127f * age + 4.56f * b->male - 12.44f;
    const int32_t fat = lroundf(1000 * (kg - ffm) / kg);
    return fat >= 20 && fat <= 750 ? fat : 0;
}

bool ble_dec_scale(const uint8_t *p, size_t n, const ble_in_t *in, ble_decoded_t *o)
{
    if (n != 10) return false; // flags, weight, date and time
    o->fmt = BLE_FMT_SCALE;
    o->model = "Mi Scale";
    if ((p[0] & (STABLE | REMOVED)) == STABLE) weight(o, ble_u16(p + 1), p[0] & 1);
    return true;
}

bool ble_dec_scale2(const uint8_t *p, size_t n, const ble_in_t *in, ble_decoded_t *o)
{
    if (n != 13) return false; // unit, flags, date and time, impedance, weight
    o->fmt = BLE_FMT_SCALE2;
    o->model = "Mi Body Composition Scale";
    if ((p[1] & (STABLE | REMOVED)) != STABLE) return true;
    const int32_t w = weight(o, ble_u16(p + 11), p[0] & 1);
    const uint16_t z = ble_u16(p + 9);
    if (!w || !(p[1] & 2) || !z || z >= 3000) return true; // shoes on, or not measured yet
    ble_put(o, BLE_P_IMPEDANCE, z);
    const int32_t fat = body_fat(in->body, in->year, w / 100.0f, z);
    if (fat) ble_put(o, BLE_P_BODY_FAT, fat);
    return true;
}
