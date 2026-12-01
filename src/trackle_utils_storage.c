/**
 ******************************************************************************
  Copyright (c) 2022 IOTREADY S.r.l.

  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at https://mozilla.org/MPL/2.0/.
 ******************************************************************************
 */

#include "trackle_utils_storage.h"
#include "trackle_utils_crypto.h"
#include <esp_log.h>
#include <esp_random.h>

// Global variables
uint8_t device_id[DEVICE_ID_LENGTH];
uint8_t private_key[PRIVATE_KEY_LENGTH];
char string_device_id[DEVICE_ID_LENGTH * 2 + 1];

nvs_handle_t config_handle;

static const char *STORAGE_TAG = "storage";

#define FACTORY_NAMESPACE "device"

static const char *factory_partition = NULL;

// Encrypted key as stored by writeKeyToFactory. Older firmware stored only the key (at most
// PRIVATE_KEY_LENGTH bytes) with the fixed IV: the stored size tells the two formats apart.
typedef struct
{
    uint8_t key[PRIVATE_KEY_LENGTH];
    uint8_t iv[TRACKLE_CRYPTO_IV_SIZE];
} key_nvs_t;

// Opens the device namespace in FACTORY_PARTITION, or in OLD_FACTORY_PARTITION if the first one is missing
static esp_err_t openFactoryStorage(nvs_open_mode_t mode, nvs_handle_t *handle)
{
    if (!factory_partition)
    {
        if (nvs_flash_init_partition(FACTORY_PARTITION) == ESP_OK)
            factory_partition = FACTORY_PARTITION;
        else if (nvs_flash_init_partition(OLD_FACTORY_PARTITION) == ESP_OK)
            factory_partition = OLD_FACTORY_PARTITION;
        else
            return ESP_ERR_NOT_FOUND;
    }

    return nvs_open_from_partition(factory_partition, FACTORY_NAMESPACE, mode, handle);
}

static esp_err_t closeFactoryStorage(nvs_handle_t handle, esp_err_t err)
{
    if (err == ESP_OK)
        err = nvs_commit(handle);
    nvs_close(handle);
    return err;
}

// Public function implementations
int initStorage(bool has_config_partition)
{
    trackle_crypto_init();

    nvs_handle_t handle;
    esp_err_t err = openFactoryStorage(NVS_READONLY, &handle);
    if (err == ESP_ERR_NOT_FOUND)
    {
        ESP_LOGE(STORAGE_TAG, "no factory partition found");
        return STORAGE_INIT_NO_FACTORY;
    }
    if (err != ESP_OK)
        return STORAGE_INIT_DEVICE_OPEN_FAIL;
    nvs_close(handle);

    ESP_LOGI(STORAGE_TAG, "Factory partition found: %s", factory_partition);

    if (has_config_partition)
    {
        err = nvs_flash_init_partition(CONFIG_PARTITION);
        if (err != ESP_OK)
            return STORAGE_INIT_CONFIG_INIT_FAIL;

        err = nvs_open_from_partition(CONFIG_PARTITION, "machine", NVS_READWRITE, &config_handle);
        if (err != ESP_OK)
            return STORAGE_INIT_CONFIG_OPEN_FAIL;
    }

    return STORAGE_INIT_SUCCESS;
}

esp_err_t readDeviceInfoFromStorage(void)
{
    esp_err_t err = ESP_OK;
    esp_err_t total_err = ESP_OK;

    // 1. Read device_id (always plain)
    size_t required_size = sizeof(device_id);
    err = readFactoryBlob("device_id", device_id, &required_size);
    if (err == ESP_OK)
    {
        ESP_LOGI(STORAGE_TAG, "Device ID read: %zu bytes", required_size);
        hexToString((unsigned char *)device_id, required_size, string_device_id, sizeof(string_device_id));
    }
    else
    {
        ESP_LOGE(STORAGE_TAG, "Failed to read device_id: %s", esp_err_to_name(err));
        total_err = err;
    }

    // 2. Read private_key
    err = readKeyFromFactory("private_key", private_key, sizeof(private_key));
    if (err != ESP_OK)
        total_err = err;

    return total_err;
}

esp_err_t writeKeyToFactory(const char *key, const uint8_t *data, size_t len)
{
    if (!key || !data || len == 0 || len > PRIVATE_KEY_LENGTH)
        return ESP_ERR_INVALID_ARG;

    key_nvs_t stored = {0};
    memcpy(stored.key, data, len);
    esp_fill_random(stored.iv, sizeof(stored.iv));

    esp_err_t err = trackle_crypto_encrypt(stored.key, sizeof(stored.key), stored.key, stored.iv);
    if (err == ESP_OK)
        err = writeFactoryBlob(key, &stored, sizeof(stored));

    if (err != ESP_OK)
        ESP_LOGE(STORAGE_TAG, "Failed to write key '%s': %s", key, esp_err_to_name(err));
    return err;
}

esp_err_t readKeyFromFactory(const char *key, uint8_t *out, size_t out_size)
{
    if (!key || !out || out_size < PRIVATE_KEY_LENGTH)
        return ESP_ERR_INVALID_ARG;

    nvs_handle_t handle;
    esp_err_t err = openFactoryStorage(NVS_READONLY, &handle);
    if (err != ESP_OK)
        return err;

    key_nvs_t stored;
    size_t size = sizeof(stored);
    err = nvs_get_blob(handle, key, &stored, &size);
    if (err == ESP_OK && size == sizeof(stored))
    {
        err = trackle_crypto_decrypt(stored.key, sizeof(stored.key), out, stored.iv);
        if (err == ESP_OK)
            ESP_LOGI(STORAGE_TAG, "Key '%s' read, encrypted with generated IV", key);
    }
    else if (err == ESP_OK && size <= PRIVATE_KEY_LENGTH)
    {
        uint8_t encrypted = 0;
        nvs_get_u8(handle, "encrypted", &encrypted);

        memcpy(out, &stored, size);
        if (encrypted == 1)
            err = trackle_crypto_decrypt(out, size, out, NULL);
        if (err == ESP_OK)
            ESP_LOGI(STORAGE_TAG, "Key '%s' read, %s", key,
                     encrypted == 1 ? "encrypted with fixed IV" : "stored in cleartext");
    }
    else if (err == ESP_OK)
    {
        err = ESP_ERR_INVALID_SIZE;
    }
    nvs_close(handle);

    if (err != ESP_OK)
        ESP_LOGE(STORAGE_TAG, "Failed to read key '%s': %s", key, esp_err_to_name(err));
    return err;
}

esp_err_t readFactoryBlob(const char *key, void *out, size_t *len)
{
    nvs_handle_t handle;
    esp_err_t err = openFactoryStorage(NVS_READONLY, &handle);
    if (err != ESP_OK)
        return err;
    err = nvs_get_blob(handle, key, out, len);
    nvs_close(handle);
    return err;
}

esp_err_t writeFactoryStr(const char *key, const char *value)
{
    nvs_handle_t handle;
    esp_err_t err = openFactoryStorage(NVS_READWRITE, &handle);
    if (err != ESP_OK)
        return err;
    return closeFactoryStorage(handle, nvs_set_str(handle, key, value));
}

esp_err_t writeFactoryBlob(const char *key, const void *data, size_t len)
{
    nvs_handle_t handle;
    esp_err_t err = openFactoryStorage(NVS_READWRITE, &handle);
    if (err != ESP_OK)
        return err;
    return closeFactoryStorage(handle, nvs_set_blob(handle, key, data, len));
}

esp_err_t writeFactoryI32(const char *key, int32_t value)
{
    nvs_handle_t handle;
    esp_err_t err = openFactoryStorage(NVS_READWRITE, &handle);
    if (err != ESP_OK)
        return err;
    return closeFactoryStorage(handle, nvs_set_i32(handle, key, value));
}

esp_err_t writeFactoryU8(const char *key, uint8_t value)
{
    nvs_handle_t handle;
    esp_err_t err = openFactoryStorage(NVS_READWRITE, &handle);
    if (err != ESP_OK)
        return err;
    return closeFactoryStorage(handle, nvs_set_u8(handle, key, value));
}

esp_err_t readConfigFromStorage(void *out_value, size_t out_size, const char *key)
{
    esp_err_t err = nvs_get_blob(config_handle, key, out_value, &out_size);
    ESP_LOGI(STORAGE_TAG, "reading config from nvs datastore for key %s", key);
    return err;
}

esp_err_t writeConfigToStorage(void *out_value, size_t out_size, const char *key)
{
    esp_err_t err = nvs_set_blob(config_handle, key, out_value, out_size);
    nvs_commit(config_handle);
    ESP_LOGI(STORAGE_TAG, "writing config in nvs datastore for key %s: %d bytes", key, out_size);
    return err;
}

#define NVS_KEY "wifi_creds"
#define SSID_SIZE 32
#define PASSWORD_SIZE 64

#define WIFI_CREDS_DATA_SIZE (SSID_SIZE + PASSWORD_SIZE)

// Struct per NVS storage. Older firmware stored only ssid and password (WIFI_CREDS_DATA_SIZE bytes),
// encrypted with the fixed IV: the stored size tells the two formats apart.
typedef struct
{
    uint8_t ssid[SSID_SIZE];
    uint8_t password[PASSWORD_SIZE];
    uint8_t iv[TRACKLE_CRYPTO_IV_SIZE];
} wifi_creds_nvs_t;

esp_err_t writeWifiConfigToStorage(const char *ssid, const char *password)
{
    if (!ssid || !password
        || strnlen(ssid, SSID_SIZE + 1) > SSID_SIZE
        || strnlen(password, PASSWORD_SIZE + 1) > PASSWORD_SIZE)
    {
        return ESP_ERR_INVALID_ARG;
    }

    wifi_creds_nvs_t creds = {0};

    // Copia e cifra ssid e password insieme, con un IV nuovo a ogni salvataggio
    strncpy((char *)creds.ssid, ssid, SSID_SIZE);
    strncpy((char *)creds.password, password, PASSWORD_SIZE);
    esp_fill_random(creds.iv, sizeof(creds.iv));

    ESP_ERROR_CHECK(trackle_crypto_encrypt((uint8_t *)&creds, WIFI_CREDS_DATA_SIZE, (uint8_t *)&creds, creds.iv));

    // Salva usando wrapper
    esp_err_t err = writeConfigToStorage(&creds, sizeof(creds), NVS_KEY);

    if (err == ESP_OK)
    {
        ESP_LOGI(STORAGE_TAG, "WiFi config saved, encrypted with generated IV");
    }
    return err;
}

esp_err_t readWifiConfigFromStorage(char *ssid, size_t ssid_len, char *password, size_t password_len)
{
    if (!ssid || !password
        || ssid_len < SSID_SIZE + 1
        || password_len < PASSWORD_SIZE + 1)
        return ESP_ERR_INVALID_ARG;

    wifi_creds_nvs_t creds;
    size_t size = sizeof(creds);

    // Lettura diretta: serve la dimensione salvata per riconoscere il formato
    esp_err_t err = nvs_get_blob(config_handle, NVS_KEY, &creds, &size);
    if (err != ESP_OK)
        return err;

    // Decifra
    bool legacy = false;
    if (size == sizeof(creds))
    {
        ESP_ERROR_CHECK(trackle_crypto_decrypt((uint8_t *)&creds, WIFI_CREDS_DATA_SIZE, (uint8_t *)&creds, creds.iv));
    }
    else if (size == WIFI_CREDS_DATA_SIZE)
    {
        ESP_ERROR_CHECK(trackle_crypto_decrypt(creds.ssid, SSID_SIZE, creds.ssid, NULL));
        ESP_ERROR_CHECK(trackle_crypto_decrypt(creds.password, PASSWORD_SIZE, creds.password, NULL));
        legacy = true;
    }
    else
    {
        ESP_LOGE(STORAGE_TAG, "Unexpected WiFi config size: %zu", size);
        return ESP_ERR_INVALID_SIZE;
    }

    // Copia output
    memcpy(ssid, creds.ssid, SSID_SIZE);
    ssid[SSID_SIZE] = '\0';
    memcpy(password, creds.password, PASSWORD_SIZE);
    password[PASSWORD_SIZE] = '\0';

    ESP_LOGI(STORAGE_TAG, "WiFi credentials read, %s",
             legacy ? "encrypted with fixed IV" : "encrypted with generated IV");

    // Il formato vecchio condivide il keystream con gli altri dati cifrati con l'IV fisso
    if (legacy && writeWifiConfigToStorage(ssid, password) == ESP_OK)
        ESP_LOGI(STORAGE_TAG, "WiFi config migrated to generated IV format");

    return ESP_OK;
}

#define WIFI_NVS_NAMESPACE "nvs.net80211"
#define WIFI_SSID_KEY "sta.ssid"
#define WIFI_PASSWORD_KEY "sta.pswd"

esp_err_t readLegacyWifiCredentials(char *ssid, size_t ssid_len, char *password, size_t password_len)
{
    if (!ssid || !password || ssid_len < SSID_SIZE + 1 || password_len < PASSWORD_SIZE + 1)
        return ESP_ERR_INVALID_ARG;

    ssid[0] = '\0';
    password[0] = '\0';

    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open(WIFI_NVS_NAMESPACE, NVS_READONLY, &nvs_handle);
    if (err != ESP_OK)
    {
        ESP_LOGE(STORAGE_TAG, "Error opening NVS namespace: %s", esp_err_to_name(err));
        return err;
    }

    size_t ssid_blob_size = 0;
    err = nvs_get_blob(nvs_handle, WIFI_SSID_KEY, NULL, &ssid_blob_size);
    if (err != ESP_OK)
    {
        ESP_LOGW(STORAGE_TAG, "WiFi SSID not found in NVS: %s", esp_err_to_name(err));
        nvs_close(nvs_handle);
        return err;
    }

    uint8_t ssid_blob[64];
    size_t blob_read_size = (ssid_blob_size > sizeof(ssid_blob)) ? sizeof(ssid_blob) : ssid_blob_size;
    err = nvs_get_blob(nvs_handle, WIFI_SSID_KEY, ssid_blob, &blob_read_size);
    if (err != ESP_OK)
    {
        ESP_LOGE(STORAGE_TAG, "Error reading SSID from NVS: %s", esp_err_to_name(err));
        nvs_close(nvs_handle);
        return err;
    }

    size_t ssid_start = 0;
    for (size_t i = 0; i < blob_read_size; i++)
    {
        if (ssid_blob[i] >= 32 && ssid_blob[i] <= 126)
        {
            ssid_start = i;
            break;
        }
    }

    size_t actual_ssid_len = blob_read_size - ssid_start;
    size_t copy_len = (actual_ssid_len < ssid_len - 1) ? actual_ssid_len : ssid_len - 1;
    memcpy(ssid, ssid_blob + ssid_start, copy_len);
    ssid[copy_len] = '\0';

    size_t password_blob_size = 0;
    err = nvs_get_blob(nvs_handle, WIFI_PASSWORD_KEY, NULL, &password_blob_size);
    if (err != ESP_OK)
    {
        ESP_LOGW(STORAGE_TAG, "WiFi password not found in NVS: %s", esp_err_to_name(err));
        nvs_close(nvs_handle);
        return err;
    }

    if (password_blob_size > password_len)
    {
        ESP_LOGE(STORAGE_TAG, "Password blob too large for buffer (%zu > %zu)", password_blob_size, password_len);
        nvs_close(nvs_handle);
        return ESP_ERR_INVALID_SIZE;
    }

    size_t actual_password_size = password_blob_size;
    err = nvs_get_blob(nvs_handle, WIFI_PASSWORD_KEY, password, &actual_password_size);
    nvs_close(nvs_handle);
    if (err != ESP_OK)
    {
        ESP_LOGE(STORAGE_TAG, "Error reading password from NVS: %s", esp_err_to_name(err));
        return err;
    }

    if (actual_password_size < password_len && (actual_password_size == 0 || password[actual_password_size - 1] != '\0'))
        password[actual_password_size] = '\0';

    ESP_LOGI(STORAGE_TAG, "Legacy WiFi credentials loaded");

    err = writeWifiConfigToStorage(ssid, password);
    if (err != ESP_OK)
        ESP_LOGE(STORAGE_TAG, "Failed to save legacy WiFi credentials: %s", esp_err_to_name(err));
    else
        ESP_LOGI(STORAGE_TAG, "Legacy WiFi credentials saved, encrypted with generated IV");
    return err;
}

esp_err_t clearLegacyWifiCredentials(void)
{
    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open(WIFI_NVS_NAMESPACE, NVS_READWRITE, &nvs_handle);
    if (err != ESP_OK)
    {
        ESP_LOGE(STORAGE_TAG, "Error opening NVS namespace for write: %s", esp_err_to_name(err));
        return err;
    }

    err = nvs_erase_key(nvs_handle, WIFI_SSID_KEY);
    if (err != ESP_OK && err != ESP_ERR_NVS_NOT_FOUND)
    {
        ESP_LOGE(STORAGE_TAG, "Error erasing SSID from NVS: %s", esp_err_to_name(err));
        nvs_close(nvs_handle);
        return err;
    }

    err = nvs_erase_key(nvs_handle, WIFI_PASSWORD_KEY);
    if (err != ESP_OK && err != ESP_ERR_NVS_NOT_FOUND)
    {
        ESP_LOGE(STORAGE_TAG, "Error erasing password from NVS: %s", esp_err_to_name(err));
        nvs_close(nvs_handle);
        return err;
    }

    err = nvs_commit(nvs_handle);
    nvs_close(nvs_handle);
    if (err != ESP_OK)
    {
        ESP_LOGE(STORAGE_TAG, "Error committing NVS changes: %s", esp_err_to_name(err));
        return err;
    }

    ESP_LOGI(STORAGE_TAG, "Legacy WiFi credentials cleared from NVS");
    return ESP_OK;
}