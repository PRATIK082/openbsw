/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

/**
 * \file
 * \ingroup csm
 */

#pragma once

#include <csm/Csm.h>

namespace csm
{

/// mbedTLS-backed crypto service.
///
/// Only built when OPENBSW_CSM_USE_MBEDTLS is enabled. Key material is held in
/// a fixed-size table; cryptographic operations are delegated to mbedTLS.
class MbedTlsCryptoService : public ICryptoService
{
public:
    static constexpr size_t MAX_KEYS = 16U;

    static MbedTlsCryptoService& instance();

    MbedTlsCryptoService(MbedTlsCryptoService const&)            = delete;
    MbedTlsCryptoService& operator=(MbedTlsCryptoService const&) = delete;

    KeyHandle importKey(KeyType type, std::uint8_t const* key, std::size_t length) override;
    bool destroyKey(KeyHandle const& key) override;

    bool aes128EcbEncrypt(KeyHandle const& key, std::uint8_t const* plaintext, std::size_t length,
                          std::uint8_t* ciphertext) override;
    bool aes128EcbDecrypt(KeyHandle const& key, std::uint8_t const* ciphertext, std::size_t length,
                          std::uint8_t* plaintext) override;
    bool sha256(std::uint8_t const* data, std::size_t length, std::uint8_t digest[32]) override;
    bool hmacSha256(KeyHandle const& key, std::uint8_t const* data, std::size_t length,
                    std::uint8_t mac[32]) override;
    bool macVerify(KeyHandle const& key, std::uint8_t const* data, std::size_t length,
                   std::uint8_t const* mac, std::size_t macLength) override;

private:
    MbedTlsCryptoService() = default;

    struct KeySlot
    {
        bool used = false;
        std::uint32_t id = 0U;
        KeyType type = KeyType::Aes128;
        std::uint8_t bytes[32]{};
        std::size_t length = 0U;
    };

    KeySlot* find(KeyHandle const& key);
    KeySlot const* find(KeyHandle const& key) const;

    KeySlot slots_[MAX_KEYS]{};
    std::uint32_t nextId_ = 1U;
};

} // namespace csm
