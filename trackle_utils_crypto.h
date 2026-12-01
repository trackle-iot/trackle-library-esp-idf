/**
 ******************************************************************************
  Copyright (c) 2022 IOTREADY S.r.l.

  This Source Code Form is subject to the terms of the Mozilla Public
  License, v. 2.0. If a copy of the MPL was not distributed with this
  file, You can obtain one at https://mozilla.org/MPL/2.0/.
 ******************************************************************************
 */

#ifndef TRACKLE_UTILS_CRIPTO_H
#define TRACKLE_UTILS_CRIPTO_H

#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

#define TRACKLE_CRYPTO_IV_SIZE 16 ///< Size of the AES-CTR IV in bytes

/**
 * @brief Initializes the crypto module.
 *
 * If an encryption key is not found in eFuse, a new one is generated and stored.
 *
 * @return ESP_OK on success, or error otherwise.
 */
esp_err_t trackle_crypto_init(void);

/**
 * @brief Encrypts a buffer using the key stored in eFuse.
 *
 * Pass a fresh random IV (e.g. from esp_fill_random()) for every encryption and store it next to
 * the ciphertext: the same IV must never encrypt different data. Pass NULL to use the legacy fixed
 * IV, kept only to read and write data produced by older firmware.
 *
 * @param input Plaintext data to encrypt.
 * @param length Length of the input data.
 * @param output Output buffer to store the ciphertext (must be at least 'length' bytes, may equal input).
 * @param iv IV of \ref TRACKLE_CRYPTO_IV_SIZE bytes, or NULL for the legacy fixed IV.
 * @return ESP_OK on success, or error otherwise.
 */
esp_err_t trackle_crypto_encrypt(const uint8_t *input, size_t length, uint8_t *output, const uint8_t *iv);

/**
 * @brief Decrypts a buffer encrypted with \ref trackle_crypto_encrypt.
 *
 * @param input Ciphertext data to decrypt.
 * @param length Length of the input data.
 * @param output Output buffer to store the plaintext (must be at least 'length' bytes, may equal input).
 * @param iv IV used for encryption, or NULL for the legacy fixed IV.
 * @return ESP_OK on success, or error otherwise.
 */
esp_err_t trackle_crypto_decrypt(const uint8_t *input, size_t length, uint8_t *output, const uint8_t *iv);

#endif
