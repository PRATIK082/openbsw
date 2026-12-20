/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <csm/MbedTlsCryptoService.h>

#include <mbedtls/aes.h>
#include <mbedtls/md.h>
#include <mbedtls/sha256.h>

#include <cstring>

namespace csm
{
namespace
{
constexpr std::size_t AES_BLOCK_SIZE = 16U;

bool constantTimeEqual(std::uint8_t const* left, std::uint8_t const* right, std::size_t length)
{
    std::uint8_t diff = 0U;
    for (std::size_t i = 0U; i < length; ++i)
    {
        diff = static_cast<std::uint8_t>(diff | (left[i] ^ right[i]));
    }
    return diff == 0U;
}
} // namespace

MbedTlsCryptoService& MbedTlsCryptoService::instance()
{
    static MbedTlsCryptoService instance;
    return instance;
}

MbedTlsCryptoService::KeySlot* MbedTlsCryptoService::find(KeyHandle const& key)
{
    for (KeySlot& slot : slots_)
    {
        if (slot.used && (slot.id == key.id))
        {
            return &slot;
        }
    }
    return nullptr;
}

MbedTlsCryptoService::KeySlot const* MbedTlsCryptoService::find(KeyHandle const& key) const
{
    for (KeySlot const& slot : slots_)
    {
        if (slot.used && (slot.id == key.id))
        {
            return &slot;
        }
    }
    return nullptr;
}

KeyHandle MbedTlsCryptoService::importKey(KeyType type, std::uint8_t const* key, std::size_t length)
{
    if ((key == nullptr) || (length == 0U) || (length > sizeof(KeySlot::bytes)))
    {
        return KeyHandle{};
    }

    for (KeySlot& slot : slots_)
    {
        if (!slot.used)
        {
            slot.used   = true;
            slot.id     = nextId_++;
            slot.type   = type;
            slot.length = length;
            (void)std::memcpy(slot.bytes, key, length);
            return KeyHandle{slot.id};
        }
    }
    return KeyHandle{};
}

bool MbedTlsCryptoService::destroyKey(KeyHandle const& key)
{
    KeySlot* const slot = find(key);
    if (slot == nullptr)
    {
        return false;
    }
    *slot = KeySlot{};
    return true;
}

bool MbedTlsCryptoService::aes128EcbEncrypt(
    KeyHandle const& key, std::uint8_t const* plaintext, std::size_t length,
    std::uint8_t* ciphertext)
{
    KeySlot const* const slot = find(key);
    if ((slot == nullptr) || (slot->type != KeyType::Aes128) || (slot->length != 16U)
        || (plaintext == nullptr) || (ciphertext == nullptr) || ((length % AES_BLOCK_SIZE) != 0U))
    {
        return false;
    }

    mbedtls_aes_context context;
    mbedtls_aes_init(&context);
    bool ok = mbedtls_aes_setkey_enc(&context, slot->bytes, 128U) == 0;
    for (std::size_t offset = 0U; ok && (offset < length); offset += AES_BLOCK_SIZE)
    {
        ok = mbedtls_aes_crypt_ecb(
                 &context, MBEDTLS_AES_ENCRYPT, &plaintext[offset], &ciphertext[offset])
             == 0;
    }
    mbedtls_aes_free(&context);
    return ok;
}

bool MbedTlsCryptoService::aes128EcbDecrypt(
    KeyHandle const& key, std::uint8_t const* ciphertext, std::size_t length,
    std::uint8_t* plaintext)
{
    KeySlot const* const slot = find(key);
    if ((slot == nullptr) || (slot->type != KeyType::Aes128) || (slot->length != 16U)
        || (ciphertext == nullptr) || (plaintext == nullptr) || ((length % AES_BLOCK_SIZE) != 0U))
    {
        return false;
    }

    mbedtls_aes_context context;
    mbedtls_aes_init(&context);
    bool ok = mbedtls_aes_setkey_dec(&context, slot->bytes, 128U) == 0;
    for (std::size_t offset = 0U; ok && (offset < length); offset += AES_BLOCK_SIZE)
    {
        ok = mbedtls_aes_crypt_ecb(
                 &context, MBEDTLS_AES_DECRYPT, &ciphertext[offset], &plaintext[offset])
             == 0;
    }
    mbedtls_aes_free(&context);
    return ok;
}

bool MbedTlsCryptoService::sha256(
    std::uint8_t const* data, std::size_t length, std::uint8_t digest[32])
{
    if ((data == nullptr) || (digest == nullptr))
    {
        return false;
    }
    return mbedtls_sha256_ret(data, length, digest, 0) == 0;
}

bool MbedTlsCryptoService::hmacSha256(
    KeyHandle const& key, std::uint8_t const* data, std::size_t length, std::uint8_t mac[32])
{
    KeySlot const* const slot = find(key);
    if ((slot == nullptr) || (slot->type != KeyType::HmacSha256) || (data == nullptr)
        || (mac == nullptr))
    {
        return false;
    }

    mbedtls_md_context_t context;
    mbedtls_md_init(&context);
    mbedtls_md_type_t const mdType = MBEDTLS_MD_SHA256;
    bool ok = mbedtls_md_setup(&context, mbedtls_md_info_from_type(mdType), 1) == 0;
    if (ok)
    {
        ok = mbedtls_md_hmac_starts(&context, slot->bytes, slot->length) == 0;
    }
    if (ok)
    {
        ok = mbedtls_md_hmac_update(&context, data, length) == 0;
    }
    if (ok)
    {
        ok = mbedtls_md_hmac_finish(&context, mac) == 0;
    }
    mbedtls_md_free(&context);
    return ok;
}

bool MbedTlsCryptoService::macVerify(
    KeyHandle const& key, std::uint8_t const* data, std::size_t length, std::uint8_t const* mac,
    std::size_t macLength)
{
    if ((mac == nullptr) || (macLength != 32U))
    {
        return false;
    }

    std::uint8_t expected[32];
    if (!hmacSha256(key, data, length, expected))
    {
        return false;
    }
    return constantTimeEqual(expected, mac, macLength);
}

} // namespace csm
