/**
 ******************************************************************************
  Copyright (c) 2022 IOTREADY S.r.l.

  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at https://mozilla.org/MPL/2.0/.
 ******************************************************************************
 */

#ifndef TRACKLE_UTILS_STORAGE_H
#define TRACKLE_UTILS_STORAGE_H

#include "nvs_flash.h"
#include "trackle_utils.h"
#include "defines.h"

/**
 * @file trackle_utils_storage.h
 * @brief Functions and globals for reading/writing Trackle credentials and firmware configuration from/to NVS.
 */

// Constants
#define CONFIG_PARTITION "nvs"
#define FACTORY_PARTITION "factory_data"
#define OLD_FACTORY_PARTITION "factory"

// External variables
extern uint8_t device_id[DEVICE_ID_LENGTH];
extern uint8_t private_key[PRIVATE_KEY_LENGTH];
extern char string_device_id[DEVICE_ID_LENGTH * 2 + 1];
extern nvs_handle_t config_handle;

// Enum per i risultati di initStorage
typedef enum
{
    STORAGE_INIT_SUCCESS = 0,           // Successo
    STORAGE_INIT_NO_FACTORY = -1,       // Nessuna factory partition trovata
    STORAGE_INIT_DEVICE_OPEN_FAIL = -2, // Errore apertura device namespace
    STORAGE_INIT_CONFIG_INIT_FAIL = -3, // Errore init config partition
    STORAGE_INIT_CONFIG_OPEN_FAIL = -4  // Errore apertura config namespace
} storage_init_result_t;

/**
 * @brief Opens NVS partition that contains device ID and private key (and configuration partition if required).
 *
 * @param has_config_partition If true, open the configuration partition too.
 * @return 0 on success, negative value on error
 */
int initStorage(bool has_config_partition);

/**
 * @brief Load Trackle device ID and private key from NVS.
 * The credentials are then stored in the \ref device_id and \ref private_key global variables.
 *
 * The private key is read with \ref readKeyFromFactory.
 * @return ESP_OK on success, other value on error.
 */
esp_err_t readDeviceInfoFromStorage(void);

/**
 * @brief Encrypt a key with a new random IV and write it, together with the IV, to the factory partition.
 *
 * @param key NVS key to write.
 * @param data Key in clear.
 * @param len Length of the key, at most \ref PRIVATE_KEY_LENGTH bytes.
 * @return ESP_OK on success, other value on error.
 */
esp_err_t writeKeyToFactory(const char *key, const uint8_t *data, size_t len);

/**
 * @brief Read and decrypt a key from the factory partition.
 *
 * Besides the format written by \ref writeKeyToFactory, keys written by older firmware are supported
 * (at most \ref PRIVATE_KEY_LENGTH bytes): plain, or encrypted with the fixed IV if the "encrypted" flag is set.
 *
 * @param key NVS key to read.
 * @param out Buffer for the key in clear; bytes after the stored key are left untouched.
 * @param out_size Size of the buffer, at least \ref PRIVATE_KEY_LENGTH bytes.
 * @return ESP_OK on success, other value on error.
 */
esp_err_t readKeyFromFactory(const char *key, uint8_t *out, size_t out_size);

/**
 * @brief Read a blob from the factory partition.
 *
 * @param key NVS key to read.
 * @param out Buffer for the blob.
 * @param len In: size of the buffer. Out: length of the blob read.
 * @return ESP_OK on success, other value on error.
 */
esp_err_t readFactoryBlob(const char *key, void *out, size_t *len);

/**
 * @brief Write a value to the factory partition.
 *
 * @param key NVS key to write.
 * @return ESP_OK on success, other value on error.
 */
esp_err_t writeFactoryStr(const char *key, const char *value);
esp_err_t writeFactoryBlob(const char *key, const void *data, size_t len);
esp_err_t writeFactoryI32(const char *key, int32_t value);
esp_err_t writeFactoryU8(const char *key, uint8_t value);

/**
 * @brief Read firmware application-specific configuration structure from NVS.
 *
 * @param out_value Location where to save read structure
 * @param out_size Size of the structure to read from NVS in bytes
 * @param key String containing the key of the configuration structure in NVS
 * @return ESP_OK on success, other value on error.
 */
esp_err_t readConfigFromStorage(void *out_value, size_t out_size, const char *key);

/**
 * @brief Write firmware application-specific configuration structure to NVS.
 *
 * @param out_value Pointer to the structure to write to NVS.
 * @param out_size Size of the structure to write in bytes.
 * @param key String containing the key of the configuration structure in NVS
 * @return ESP_OK on success, other value on error.
 */
esp_err_t writeConfigToStorage(void *out_value, size_t out_size, const char *key);

/**
 * @brief Write encrypted WiFi credentials to NVS
 *
 * @param ssid SSID to be saved
 * @param password Password to be saved
 * @return ESP_OK on success, other value on error.
 */
esp_err_t writeWifiConfigToStorage(const char *ssid, const char *password);

/**
 * @brief Read and decrypt WiFi credentials from NVS
 *
 * @param ssid Buffer to store the SSID (must be at least 33 bytes)
 * @param ssid_len Size of the SSID buffer
 * @param password Buffer to store the password (must be at least 65 bytes)
 * @param password_len Size of the password buffer
 * @return ESP_OK on success, other value on error.
 */
esp_err_t readWifiConfigFromStorage(char *ssid, size_t ssid_len, char *password, size_t password_len);

/**
 * @brief Read WiFi SSID and password saved by the ESP32 WiFi stack and store them in the new format.
 *
 * Reads the credentials from the NVS namespace used by the WiFi driver (nvs.net80211,
 * keys sta.ssid and sta.pswd). On success they are written with \ref writeWifiConfigToStorage,
 * encrypted with a new random IV.
 *
 * @param ssid Buffer to store the SSID (must be at least 33 bytes)
 * @param ssid_len Size of the SSID buffer
 * @param password Buffer to store the password (must be at least 65 bytes)
 * @param password_len Size of the password buffer
 * @return ESP_OK on success, other value on error.
 *         - ESP_ERR_INVALID_ARG: Invalid parameters
 *         - ESP_ERR_NVS_NOT_FOUND: SSID or password not found in NVS
 */
esp_err_t readLegacyWifiCredentials(char *ssid, size_t ssid_len, char *password, size_t password_len);

/**
 * @brief Remove the WiFi credentials saved by the ESP32 WiFi stack.
 *
 * Erases sta.ssid and sta.pswd from the nvs.net80211 namespace. Credentials already
 * stored by \ref readLegacyWifiCredentials are left in place.
 *
 * @return ESP_OK on success, other value on error.
 */
esp_err_t clearLegacyWifiCredentials(void);

// void dump_namespace(const char *namespace);

#endif /* TRACKLE_UTILS_STORAGE_H */