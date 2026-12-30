# xzg_ble_component: ESPHome Bluetooth proxy (CONFIG_XZG_BLE_PROXY) and parser on the device (CONFIG_XZG_BLE_PARSE), both on NimBLE.
# Only what is switched on is compiled; the headers in include/ are always exported.
set(ble_srcs "src/ble_pause.c") # always: xzg_ble_pause() says INVALID_STATE when nothing runs
if(CONFIG_XZG_BLE_PROXY OR CONFIG_XZG_BLE_PARSE)
    list(APPEND ble_srcs "src/ble_filter.c" "src/ble_scan.c")
endif()
if(CONFIG_XZG_BLE_PROXY)
    list(APPEND ble_srcs "src/api_server.c" "src/api_msgs.c" "src/pb.c" "src/frame.c" "src/noise.c" "src/entities.c" "src/gatt_nimble.c" "src/proxy.c")
endif()
if(CONFIG_XZG_BLE_PARSE)
    list(APPEND ble_srcs
        "parse/ble_parse.c" "parse/ble_props.c" "parse/ble_bthome.c" "parse/ble_beacon.c" "parse/ble_std.c"
        "parse/ble_mibeacon.c" "parse/ble_atc.c" "parse/ble_scale.c" "parse/ble_ccm.c"
        "core/ble_dev.c" "core/ble_store.c" "core/ble_cmd.c" "core/ble_task.c" "core/ble_out.c"
        "mqtt/ble_mqtt.c" "mqtt/ble_disc.c" "mqtt/ble_disc_ha.c" "mqtt/ble_disc_homed.c"
        "api/ble_http.c")
endif()
idf_component_register(
    SRCS ${ble_srcs}
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "src" "parse" "core" "mqtt"
    REQUIRES esp_common esp_http_server
    PRIV_REQUIRES bt nvs_flash esp_timer esp_hw_support esp_netif mbedtls mdns cjson)

if(CONFIG_XZG_BLE_PROXY)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE
        API_SERVER_MAX_CLIENTS=${CONFIG_XZG_BLE_PROXY_MAX_CLIENTS}
        API_SERVER_TX_CAP=${CONFIG_XZG_BLE_PROXY_TX_QUEUE}
        NOISE_BACKEND_PSA)
    target_compile_options(${COMPONENT_LIB} PRIVATE -Wno-misleading-indentation)
endif()
