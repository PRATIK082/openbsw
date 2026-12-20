/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#pragma once

#include <csm/Csm.h>
#include <updateverify/ISignatureVerifier.h>
#include <updateverify/UpdateManifest.h>

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace updateverify_test
{

inline constexpr std::uint8_t HMAC_KEY[16] = {
    0x2b, 0x7e, 0x15, 0x16, 0x28, 0xae, 0xd2, 0xa6, 0xab, 0xf7, 0x15, 0x88, 0x09, 0xcf, 0x4f, 0x3c};

inline csm::KeyHandle importTestKey(csm::ICryptoService& crypto)
{
    return crypto.importKey(csm::KeyType::HmacSha256, HMAC_KEY, sizeof(HMAC_KEY));
}

/// Build a manifest for \p image and sign its header with \p key.
inline updateverify::UpdateManifest makeSignedManifest(
    csm::ICryptoService& crypto,
    csm::KeyHandle const& key,
    std::uint8_t const* image,
    std::size_t imageLength,
    std::uint32_t antiRollbackCounter,
    std::uint32_t targetId)
{
    updateverify::UpdateManifest manifest;
    manifest.targetId            = targetId;
    manifest.imageLength         = static_cast<std::uint32_t>(imageLength);
    manifest.antiRollbackCounter = antiRollbackCounter;
    manifest.signatureLength     = 32U;
    (void)crypto.sha256(image, imageLength, manifest.imageHash);

    std::uint8_t signedRegion[updateverify::UpdateManifest::FIXED_SIZE] = {};
    (void)manifest.serializeSignedRegion(signedRegion, sizeof(signedRegion));
    (void)crypto.hmacSha256(key, signedRegion, sizeof(signedRegion), manifest.signature);
    return manifest;
}

/// Configurable signature verifier double.
class FakeSignatureVerifier : public updateverify::ISignatureVerifier
{
public:
    bool verify(
        std::uint8_t const* data,
        std::size_t length,
        std::uint8_t const* /* signature */,
        std::size_t signatureLength) override
    {
        ++callCount;
        lastDataLength      = length;
        lastSignatureLength = signatureLength;
        if ((data != nullptr) && (length <= sizeof(lastData)))
        {
            std::memcpy(lastData, data, length);
        }
        return result;
    }

    bool result{true};
    std::uint32_t callCount{0U};
    std::size_t lastDataLength{0U};
    std::size_t lastSignatureLength{0U};
    std::uint8_t lastData[updateverify::UpdateManifest::FIXED_SIZE]{};
};

} // namespace updateverify_test
