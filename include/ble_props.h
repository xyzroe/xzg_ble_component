#pragma once
// All values the parser knows. ONE table drives decoding, the state JSON, Home Assistant, HOMEd and the web API.
// Rules: docs/BLE_INTERFACES.md, "Values". New rows go to the end of their block; names are stored in devices.json and must not change.
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BLE_K_NUM,   // raw / 10^dec                                         HA sensor
    BLE_K_BIN,   // raw 0 / 1                                            HA binary_sensor
    BLE_K_EVENT, // raw = ble_event_t | steps << 8, never stored         HA event
    BLE_K_TEXT,  // text of the device (one text per advertisement), raw unused   HA sensor
    BLE_K_TIME,  // raw = unix seconds, ISO 8601 in JSON                 HA sensor, device_class timestamp
    BLE_K_VER,   // raw = up to 4 version bytes, "1.2.3"                 HA sensor
} ble_kind_t;

typedef enum { BLE_ST_NONE, BLE_ST_MEAS, BLE_ST_TOTAL, BLE_ST_INC } ble_state_class_t; // measurement, total, total_increasing

#define BLE_F_DIAG 1 // entity category diagnostic
#define BLE_F_OFF 2  // Home Assistant: entity disabled by default

// X(ID, name = JSON key, kind, decimals, unit, HA device_class, state class, HOMEd expose, flags)
#define BLE_PROPS(X) \
    /* numbers */ \
    X(TEMPERATURE, "temperature", NUM, 2, "°C", "temperature", MEAS, "temperature", 0) \
    X(HUMIDITY, "humidity", NUM, 2, "%", "humidity", MEAS, "humidity", 0) \
    X(BATTERY, "battery", NUM, 0, "%", "battery", MEAS, "battery", BLE_F_DIAG) \
    X(VOLTAGE, "voltage", NUM, 3, "V", "voltage", MEAS, "voltage", 0) \
    X(PRESSURE, "pressure", NUM, 2, "hPa", "pressure", MEAS, "pressure", 0) \
    X(ILLUMINANCE, "illuminance", NUM, 2, "lx", "illuminance", MEAS, "illuminance", 0) \
    X(MOISTURE, "moisture", NUM, 2, "%", "moisture", MEAS, "moisture", 0) \
    X(CONDUCTIVITY, "conductivity", NUM, 0, "μS/cm", "conductivity", MEAS, "conductivity", 0) \
    X(WEIGHT, "weight", NUM, 2, "kg", "weight", MEAS, "weight", 0) \
    X(IMPEDANCE, "impedance", NUM, 0, "Ω", NULL, MEAS, "impedance", 0) \
    X(BODY_FAT, "body_fat", NUM, 1, "%", NULL, MEAS, "bodyFat", 0) \
    X(DEW_POINT, "dew_point", NUM, 2, "°C", "temperature", MEAS, "dewPoint", 0) \
    X(COUNT, "count", NUM, 0, NULL, NULL, MEAS, "count", 0) \
    X(ENERGY, "energy", NUM, 3, "kWh", "energy", INC, "energy", 0) \
    X(POWER, "power", NUM, 2, "W", "power", MEAS, "power", 0) \
    X(CURRENT, "current", NUM, 3, "A", "current", MEAS, "current", 0) \
    X(PM25, "pm25", NUM, 0, "μg/m³", "pm25", MEAS, "pm25", 0) \
    X(PM10, "pm10", NUM, 0, "μg/m³", "pm10", MEAS, "pm10", 0) \
    X(CO2, "co2", NUM, 0, "ppm", "carbon_dioxide", MEAS, "co2", 0) \
    X(TVOC, "tvoc", NUM, 0, "μg/m³", "volatile_organic_compounds", MEAS, "voc", 0) \
    X(FORMALDEHYDE, "formaldehyde", NUM, 2, "mg/m³", "volatile_organic_compounds", MEAS, "formaldehyde", 0) \
    X(ROTATION, "rotation", NUM, 1, "°", NULL, MEAS, "rotation", 0) \
    X(DISTANCE, "distance", NUM, 3, "m", "distance", MEAS, "distance", 0) \
    X(DURATION, "duration", NUM, 3, "s", "duration", MEAS, "duration", 0) \
    X(SPEED, "speed", NUM, 2, "m/s", "speed", MEAS, "speed", 0) \
    X(ACCELERATION, "acceleration", NUM, 3, "m/s²", NULL, MEAS, "acceleration", 0) \
    X(GYROSCOPE, "gyroscope", NUM, 3, "°/s", NULL, MEAS, "gyroscope", 0) \
    X(UV_INDEX, "uv_index", NUM, 1, NULL, NULL, MEAS, "uvIndex", 0) \
    X(VOLUME, "volume", NUM, 2, "L", "volume", TOTAL, "volume", 0) \
    X(VOLUME_STORAGE, "volume_storage", NUM, 2, "L", "volume_storage", MEAS, "volumeStorage", 0) \
    X(FLOW, "volume_flow_rate", NUM, 3, "m³/h", "volume_flow_rate", MEAS, "flow", 0) \
    X(GAS, "gas", NUM, 3, "m³", "gas", INC, "gasVolume", 0) \
    X(WATER, "water", NUM, 2, "L", "water", INC, "water", 0) \
    X(DIRECTION, "direction", NUM, 2, "°", NULL, MEAS, "direction", 0) \
    X(PRECIPITATION, "precipitation", NUM, 1, "mm", "precipitation", MEAS, "precipitation", 0) \
    X(ROTATIONAL_SPEED, "rotational_speed", NUM, 0, "rpm", NULL, MEAS, "rotationalSpeed", 0) \
    X(LIGHT_LEVEL, "light_level", NUM, 0, NULL, NULL, MEAS, "lightLevel", 0) \
    X(FREQUENCY, "frequency", NUM, 2, "Hz", "frequency", MEAS, "frequency", 0) \
    X(PROGRESS, "progress", NUM, 0, "%", NULL, MEAS, "progress", 0) \
    X(CONSUMABLE, "consumable", NUM, 0, "%", NULL, MEAS, "consumable", BLE_F_DIAG) \
    X(CHANNEL, "channel", NUM, 0, NULL, NULL, NONE, "channel", BLE_F_DIAG) \
    X(SETTINGS_REVISION, "settings_revision", NUM, 0, NULL, NULL, NONE, "settingsRevision", BLE_F_DIAG | BLE_F_OFF) \
    X(DEVICE_TYPE, "device_type_id", NUM, 0, NULL, NULL, NONE, "deviceType", BLE_F_DIAG | BLE_F_OFF) \
    X(MAJOR, "major", NUM, 0, NULL, NULL, NONE, "major", BLE_F_DIAG) \
    X(MINOR, "minor", NUM, 0, NULL, NULL, NONE, "minor", BLE_F_DIAG) \
    X(TX_POWER, "tx_power", NUM, 0, "dBm", "signal_strength", MEAS, "txPower", BLE_F_DIAG | BLE_F_OFF) \
    X(UPTIME, "uptime", NUM, 1, "s", "duration", MEAS, "uptime", BLE_F_DIAG | BLE_F_OFF) \
    X(ADV_COUNT, "adv_count", NUM, 0, NULL, NULL, INC, "messageCount", BLE_F_DIAG | BLE_F_OFF) \
    X(RSSI, "rssi", NUM, 0, "dBm", "signal_strength", MEAS, "rssi", BLE_F_DIAG | BLE_F_OFF) /* of every device, from the radio, never in ble_decoded_t */ \
    /* on / off: true = the word (open, wet, detected, unlocked, low) */ \
    X(GENERIC, "generic", BIN, 0, NULL, NULL, NONE, "generic", 0) \
    X(POWER_ON, "power_on", BIN, 0, NULL, "power", NONE, "powerOn", 0) \
    X(OPENING, "opening", BIN, 0, NULL, "opening", NONE, "contact", 0) \
    X(BATTERY_LOW, "battery_low", BIN, 0, NULL, "battery", NONE, "batteryLow", BLE_F_DIAG) \
    X(BATTERY_CHARGING, "battery_charging", BIN, 0, NULL, "battery_charging", NONE, "batteryCharging", BLE_F_DIAG) \
    X(CARBON_MONOXIDE, "carbon_monoxide", BIN, 0, NULL, "carbon_monoxide", NONE, "carbonMonoxide", 0) \
    X(COLD, "cold", BIN, 0, NULL, "cold", NONE, "cold", 0) \
    X(CONNECTIVITY, "connectivity", BIN, 0, NULL, "connectivity", NONE, "connectivity", BLE_F_DIAG) \
    X(DOOR, "door", BIN, 0, NULL, "door", NONE, "door", 0) \
    X(GARAGE_DOOR, "garage_door", BIN, 0, NULL, "garage_door", NONE, "garageDoor", 0) \
    X(GAS_DETECTED, "gas_detected", BIN, 0, NULL, "gas", NONE, "gas", 0) \
    X(HEAT, "heat", BIN, 0, NULL, "heat", NONE, "heat", 0) \
    X(LIGHT, "light", BIN, 0, NULL, "light", NONE, "lightDetected", 0) \
    X(UNLOCKED, "unlocked", BIN, 0, NULL, "lock", NONE, "unlocked", 0) \
    X(WATER_LEAK, "water_leak", BIN, 0, NULL, "moisture", NONE, "waterLeak", 0) \
    X(MOTION, "motion", BIN, 0, NULL, "motion", NONE, "motion", 0) \
    X(MOVING, "moving", BIN, 0, NULL, "moving", NONE, "moving", 0) \
    X(OCCUPANCY, "occupancy", BIN, 0, NULL, "occupancy", NONE, "occupancy", 0) \
    X(PLUG, "plug", BIN, 0, NULL, "plug", NONE, "plug", 0) \
    X(PRESENCE, "presence", BIN, 0, NULL, "presence", NONE, "presence", 0) \
    X(PROBLEM, "problem", BIN, 0, NULL, "problem", NONE, "problem", 0) \
    X(RUNNING, "running", BIN, 0, NULL, "running", NONE, "isRunning", 0) \
    X(SAFETY, "safety", BIN, 0, NULL, "safety", NONE, "safety", 0) \
    X(SMOKE, "smoke", BIN, 0, NULL, "smoke", NONE, "smoke", 0) \
    X(SOUND, "sound", BIN, 0, NULL, "sound", NONE, "noise", 0) \
    X(TAMPER, "tamper", BIN, 0, NULL, "tamper", NONE, "tamper", BLE_F_DIAG) \
    X(VIBRATION, "vibration", BIN, 0, NULL, "vibration", NONE, "vibration", 0) \
    X(WINDOW, "window", BIN, 0, NULL, "window", NONE, "window", 0) \
    /* events */ \
    X(BUTTON, "button", EVENT, 0, NULL, "button", NONE, "action", 0) \
    X(DIMMER, "dimmer", EVENT, 0, NULL, NULL, NONE, "dimmer", 0) \
    X(COMMAND, "command", EVENT, 0, NULL, NULL, NONE, "command", 0) \
    /* the rest */ \
    X(TEXT, "text", TEXT, 0, NULL, NULL, NONE, "text", 0) \
    X(RAW, "raw", TEXT, 0, NULL, NULL, NONE, "raw", BLE_F_DIAG) \
    X(URL, "url", TEXT, 0, NULL, NULL, NONE, "url", 0) \
    X(UUID, "uuid", TEXT, 0, NULL, NULL, NONE, "uuid", BLE_F_DIAG) \
    X(TIMESTAMP, "timestamp", TIME, 0, NULL, "timestamp", NONE, "timestamp", 0) \
    X(FIRMWARE, "firmware", VER, 0, NULL, NULL, NONE, "firmware", BLE_F_DIAG | BLE_F_OFF)

typedef enum {
    BLE_P_NONE, // 0 = end / unknown
#define X(id, ...) BLE_P_##id,
    BLE_PROPS(X)
#undef X
    BLE_P_COUNT_
} ble_prop_t;

typedef struct {
    const char *name, *unit, *ha_class, *homed;
    uint8_t kind, dec, state, flags;
} ble_prop_info_t;
const ble_prop_info_t *ble_prop(uint8_t prop); // BLE_P_NONE or out of range: NULL
uint8_t ble_prop_find(const char *name);       // by JSON key without "_2"; 0 = unknown

// Events. The word of each code: ble_event_name(); the words a property can send: ble_event_mask()
#define BLE_EVENTS(X) \
    X(PRESS, "press") X(DOUBLE, "double_press") X(TRIPLE, "triple_press") X(LONG, "long_press") X(LONG_DOUBLE, "long_double_press") \
    X(LONG_TRIPLE, "long_triple_press") X(HOLD, "hold_press") X(RELEASE, "hold_release") \
    X(LEFT, "rotate_left") X(RIGHT, "rotate_right") \
    X(OFF, "off") X(ON, "on") X(TOGGLE, "toggle") X(STEP_UP, "step_up") X(STEP_DOWN, "step_down") \
    X(OTHER, "other")
typedef enum {
#define X(id, ...) BLE_EV_##id,
    BLE_EVENTS(X)
#undef X
    BLE_EV_COUNT_
} ble_event_t;
#define BLE_EVENT(code, steps) ((int32_t)((code) | (uint32_t)(uint8_t)(steps) << 8))
const char *ble_event_name(int32_t raw);
uint32_t ble_event_mask(uint8_t prop); // bit n = ble_event_t n

#ifdef __cplusplus
}
#endif
