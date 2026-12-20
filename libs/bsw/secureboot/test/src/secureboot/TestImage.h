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

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

#include <csm/Csm.h>
#include <etl/span.h>
#include <secureboot/ImageHeader.h>

namespace securebootTest
{

inline void writeU16(std::vector<std::uint8_t>& out, std::size_t offset, std::uint16_t value)
{
    out[offset]      = static_cast<std::uint8_t>(value & 0xFFU);
    out[offset + 1U] = static_cast<std::uint8_t>((value >> 8U) & 0xFFU);
}

inline void writeU32(std::vector<std::uint8_t>& out, std::size_t offset, std::uint32_t value)
{
    out[offset]      = static_cast<std::uint8_t>(value & 0xFFU);
    out[offset + 1U] = static_cast<std::uint8_t>((value >> 8U) & 0xFFU);
    out[offset + 2U] = static_cast<std::uint8_t>((value >> 16U) & 0xFFU);
    out[offset + 3U] = static_cast<std::uint8_t>((value >> 24U) & 0xFFU);
}

inline etl::span<std::uint8_t const> asSpan(std::vector<std::uint8_t> const& image)
{
    return etl::span<std::uint8_t const>(image.data(), image.size());
}

/// Knobs for producing valid or deliberately broken images in tests.
struct ImageOptions
{
    std::uint32_t magic{secureboot::ImageHeader::MAGIC};
    std::uint16_t version{secureboot::ImageHeader::FORMAT_VERSION};
    std::uint16_t reserved{0U};
    std::uint32_t declaredLength{0U}; // 0 uses the real payload length
    std::uint32_t counter{1U};
    std::uint16_t signatureLength{0U}; // 0 uses the full MAC length
    std::uint16_t reserved2{0U};
    bool validSignature{true};
};

/// Build a serialized image with a correct hash and HMAC over \p payload.
inline std::vector<std::uint8_t> buildImage(
    std::vector<std::uint8_t> const& payload,
    csm::ICryptoService& crypto,
    csm::KeyHandle key,
    ImageOptions const& options = ImageOptions{})
{
    std::uint8_t hash[32] = {};
    crypto.sha256(payload.data(), payload.size(), hash);

    std::uint8_t mac[32] = {};
    crypto.hmacSha256(key, hash, sizeof(hash), mac);
    if (!options.validSignature)
    {
        mac[0] = static_cast<std::uint8_t>(mac[0] ^ 0x01U);
    }

    std::size_t const signatureLength
        = (options.signatureLength == 0U) ? sizeof(mac) : options.signatureLength;
    std::uint32_t const imageLength = (options.declaredLength == 0U)
                                          ? static_cast<std::uint32_t>(payload.size())
                                          : options.declaredLength;

    std::vector<std::uint8_t> image(
        secureboot::ImageHeader::SERIALIZED_SIZE + signatureLength + payload.size(), 0U);
    writeU32(image, 0U, options.magic);
    writeU16(image, 4U, options.version);
    writeU16(image, 6U, options.reserved);
    writeU32(image, 8U, imageLength);
    writeU32(image, 12U, options.counter);
    std::memcpy(image.data() + 16U, hash, sizeof(hash));
    writeU16(image, 48U, static_cast<std::uint16_t>(signatureLength));
    writeU16(image, 50U, options.reserved2);
    std::memcpy(image.data() + secureboot::ImageHeader::SERIALIZED_SIZE, mac, signatureLength);
    std::memcpy(
        image.data() + secureboot::ImageHeader::SERIALIZED_SIZE + signatureLength,
        payload.data(),
        payload.size());
    return image;
}

} // namespace securebootTest
