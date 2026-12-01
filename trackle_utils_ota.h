/**
 ******************************************************************************
  Copyright (c) 2022 IOTREADY S.r.l.

  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at https://mozilla.org/MPL/2.0/.
 ******************************************************************************
 */

#ifndef TRACKLE_UTILS_OTA_H
#define TRACKLE_UTILS_OTA_H

#include "esp_ota_ops.h"
#include "esp_http_client.h"
#include "esp_https_ota.h"
#include "esp_crc.h"
#include "psa/crypto.h"

#include "trackle_utils.h"

/**
 * @file trackle_utils_ota.h
 * @brief Utilities to implement Over The Air firmware updates.
 */

// Global OTA timeout (includes download and HTTP operations)
#define OTA_TIMEOUT (30 * 60 * 1000) // 30 minutes

// Publish progress when the download advances by this percentage,
// or after this many seconds if it is slower. One message either way.
#define OTA_PROGRESS_PERCENT 10
#define OTA_PROGRESS_SECONDS 15

// Enums
/**
 * @brief Synthetic list of available OTA error for esp_https_ota
 */
typedef enum
{
    OTA_ERR_OK = 0,             /*!< No error */
    OTA_ERR_ALREADY_RUNNING,    /*!< OTA already in progress */
    OTA_ERR_PARTITION,          /*!< partition error (not found, invalid, conflict, etc..) */
    OTA_ERR_MEMORY,             /*!< not enough free memory */
    OTA_ERR_VALIDATE_FAILED,    /*!< image validation failed (crc, wrong platform, etc..) */
    OTA_ERR_INCOMPLETE,         /*!< download interrupter */
    OTA_ERR_COMPLETING,         /*!< download completed but image not validated */
    OTA_ERR_GENERIC,            /*!< all other errors */
    OTA_ERR_VALIDATE_CA_FAILED, /*!< error validating https server root CA */
    OTA_ERR_SIGNATURE_FAILED,   /*!< error validating firmware signature */
    OTA_ERR_HTTP_CONNECTION,    /*!< error in HTTP or HTTPS connection */
} Ota_Error;

typedef enum
{
    OTA_MSG_DONE = 0,
    OTA_MSG_UPDATE
} Ota_Message;

// Structures
typedef struct
{
    char url[256];
    uint32_t start_timestamp;
    uint32_t firmware_crc32_ota;
    uint32_t actual_crc32_ota;
    uint8_t calculated_hash[32];
    bool certificate_verification_error;
    bool sha256_initialized;
    psa_hash_operation_t sha256_ctx;
} ota_data;

/**
 * @brief Callback meant to be given as parameter to \ref trackleSetOtaUpdateCallback to implement OTA via URL.
 *
 * @param url string containing the "url" key, that points to the URL of the firmware to be downloaded.
 * @param crc crc32 of the firmware, needed to validate it after download
 */
int firmware_ota_url(const char *url, uint32_t crc);

/**
 * Sets the certificate to validate the CA.
 *
 * @param cert_pem The PEM encoded certificate.
 * @return true if the validation is successful, false otherwise.
 */
bool set_https_ota_certificate(const char *cert_pem);

/**
 * @brief Optional callback for DUT/test harness to observe CRC/signature decisions.
 *
 * When set, firmware_ota_url emits messages such as
 * crc32_not_checked, crc32_correct, crc32_mismatch,
 * signature_verified, signature_failed, signature_skipped.
 * Production apps leave this unset (no-op).
 */
typedef void (*trackle_ota_dut_event_cb_t)(const char *msg);
void trackle_ota_set_dut_event_callback(trackle_ota_dut_event_cb_t cb);

/**
 * @brief Start a local OTA, where the firmware is pushed in chunks by a local client (ex. Bluetooth).
 *
 * The image is checked with the same CRC32 and signature rules of the cloud OTA, except that the
 * signature check is never skipped. The signature must be set before with \ref trackleSetOtaSignature.
 * Not thread safe: callers must serialize begin/write/finish/abort.
 *
 * @param image_size total size in bytes of the firmware image
 * @param crc32 crc32 of the firmware, 0 to skip the check
 * @return an \ref Ota_Error
 */
int trackle_ota_sink_begin(size_t image_size, uint32_t crc32);

/**
 * @brief Write the next chunk of the image started with \ref trackle_ota_sink_begin.
 *
 * On error the local OTA is aborted.
 *
 * @return an \ref Ota_Error
 */
int trackle_ota_sink_write(const uint8_t *data, size_t len);

/**
 * @brief Verify the received image and set it as boot partition. The caller must restart the device.
 *
 * On error the local OTA is aborted.
 *
 * @return an \ref Ota_Error
 */
int trackle_ota_sink_finish(void);

/**
 * @brief Abort the local OTA in progress, if any.
 */
void trackle_ota_sink_abort(void);

bool trackle_ota_sink_active(void);
size_t trackle_ota_sink_written(void);
size_t trackle_ota_sink_image_size(void);

#endif /* TRACKLE_UTILS_OTA_H */