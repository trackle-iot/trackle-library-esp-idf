# Fetch trackle-library release from GitHub

if(NOT EXISTS "${CMAKE_CURRENT_LIST_DIR}/.trackle_developer")
     include(FetchContent)
     set(TRACKLE_LIBRARY_DIR "${CMAKE_CURRENT_LIST_DIR}/trackle-library")

     FetchContent_Populate(trackle-library
          URL "https://github.com/trackle-iot/trackle-library-cpp/releases/download/v4.5.2/trackle-library-cpp-v4.5.2.tar.gz"
          SOURCE_DIR "${TRACKLE_LIBRARY_DIR}"
     )
endif()

set(TRACKLE_SRCS
     "${COMPONENT_DIR}/trackle_esp32.c"
     "${COMPONENT_DIR}/trackle_esp32_cpp.cpp"
     "${COMPONENT_DIR}/trackle-library/src/chunked_transfer.cpp"
     "${COMPONENT_DIR}/trackle-library/src/coap.cpp"
     "${COMPONENT_DIR}/trackle-library/src/coap_channel.cpp"
     "${COMPONENT_DIR}/trackle-library/src/diagnostic.cpp"
     "${COMPONENT_DIR}/trackle-library/src/dtls_message_channel.cpp"
     "${COMPONENT_DIR}/trackle-library/src/dtls_protocol.cpp"
     "${COMPONENT_DIR}/trackle-library/src/events.cpp"
     "${COMPONENT_DIR}/trackle-library/src/trackle.cpp"
     "${COMPONENT_DIR}/trackle-library/src/trackle_cloud_api.cpp"
     "${COMPONENT_DIR}/trackle-library/src/trackle_cloud_events.cpp"
     "${COMPONENT_DIR}/trackle-library/src/trackle_interface.cpp"
     "${COMPONENT_DIR}/trackle-library/src/logging.cpp"
     "${COMPONENT_DIR}/trackle-library/src/diagnostic.cpp"
     "${COMPONENT_DIR}/trackle-library/src/messages.cpp"
     "${COMPONENT_DIR}/trackle-library/src/protocol.cpp"
     "${COMPONENT_DIR}/trackle-library/src/protocol_defs.cpp"
     "${COMPONENT_DIR}/trackle-library/src/publisher.cpp"
     "${COMPONENT_DIR}/trackle-library/src/trackle_protocol_functions.cpp"
     "${COMPONENT_DIR}/trackle-library/lib/tinydtls/aes/rijndael.c"
     "${COMPONENT_DIR}/trackle-library/lib/tinydtls/aes/rijndael_wrap.c"
     "${COMPONENT_DIR}/trackle-library/lib/tinydtls/sha2/sha2.c"
     "${COMPONENT_DIR}/trackle-library/lib/tinydtls/ccm.c"
     "${COMPONENT_DIR}/trackle-library/lib/tinydtls/crypto.c"
     "${COMPONENT_DIR}/trackle-library/lib/tinydtls/dtls.c"
     "${COMPONENT_DIR}/trackle-library/lib/tinydtls/dtls_debug.c"
     "${COMPONENT_DIR}/trackle-library/lib/tinydtls/dtls_prng.c"
     "${COMPONENT_DIR}/trackle-library/lib/tinydtls/dtls_time.c"
     "${COMPONENT_DIR}/trackle-library/lib/tinydtls/hmac.c"
     "${COMPONENT_DIR}/trackle-library/lib/tinydtls/netq.c"
     "${COMPONENT_DIR}/trackle-library/lib/tinydtls/peer.c"
     "${COMPONENT_DIR}/trackle-library/lib/tinydtls/session.c"
     "${COMPONENT_DIR}/trackle-library/lib/micro-ecc/uECC.c"
     "${COMPONENT_DIR}/src/trackle_utils.c"
     "${COMPONENT_DIR}/src/trackle_utils_claimcode.c"
     "${COMPONENT_DIR}/src/trackle_utils_ota.c"
     "${COMPONENT_DIR}/src/trackle_utils_storage.c"
     "${COMPONENT_DIR}/src/trackle_utils_wifi.c"
     "${COMPONENT_DIR}/src/trackle_utils_crypto.c"
     "${COMPONENT_DIR}/src/trackle_utils_provisioning.c"
)

# board_build.cmake_extra_args = -DTRACKLE_DISABLE_BT=1
# Drops BLE provisioning sources so targets without NimBLE do not hit the #error
# in trackle_utils_bt_provision.h.
if(NOT TRACKLE_DISABLE_BT)
     list(APPEND TRACKLE_SRCS
          "${COMPONENT_DIR}/src/trackle_utils_bt_functions.c"
          "${COMPONENT_DIR}/src/trackle_utils_bt_provision.c"
     )
endif()

idf_component_register(SRCS ${TRACKLE_SRCS}
     INCLUDE_DIRS "." "./trackle-library/include" "./trackle-library/lib/tinydtls" "./trackle-library/lib/tinydtls/aes" "./trackle-library/lib/tinydtls/sha2" "./trackle-library/lib/micro-ecc"
     REQUIRES efuse mbedtls nvs_flash esp_system app_update esp_http_client esp_https_ota network_provisioning esp_wifi esp_driver_uart)

if(TRACKLE_DISABLE_BT)
     message(STATUS "trackle-library-esp-idf: Bluetooth disabled (TRACKLE_DISABLE_BT)")
     idf_build_set_property(COMPILE_DEFINITIONS "TRACKLE_DISABLE_BT" APPEND)
     target_compile_definitions(${COMPONENT_TARGET} PUBLIC TRACKLE_DISABLE_BT)
endif()

if(IDF_VERSION_MAJOR LESS 6)
     message(FATAL_ERROR "trackle-library-esp-idf requires ESP-IDF >= 6.0.0 (found ${IDF_VERSION_MAJOR}.${IDF_VERSION_MINOR}.${IDF_VERSION_PATCH})")
endif()

target_link_libraries(${COMPONENT_TARGET} "-u custom_app_desc")
target_compile_definitions(${COMPONENT_TARGET} PUBLIC "-DWITH_ESPIDF")
