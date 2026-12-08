/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <secureboot/SecureBootVerifier.h>

#include <etl/array.h>
#include <secureboot/ImageHeader.h>

namespace secureboot
{

namespace
{

bool hashMatches(
    etl::array<std::uint8_t, ImageHeader::HASH_LENGTH> const& computed,
    etl::array<std::uint8_t, ImageHeader::HASH_LENGTH> const& expected)
{
    std::uint8_t diff = 0U;
    for (std::size_t i = 0U; i < ImageHeader::HASH_LENGTH; ++i)
    {
        diff |= static_cast<std::uint8_t>(computed[i] ^ expected[i]);
    }
    return diff == 0U;
}

} // namespace

SecureBootVerifier::SecureBootVerifier(
    csm::ICryptoService& crypto,
    ISignatureVerifier& signatureVerifier,
    IRollbackCounterStorage& counterStorage,
    std::size_t maxImageLength)
: _crypto(&crypto)
, _signatureVerifier(&signatureVerifier)
, _counterStorage(&counterStorage)
, _maxImageLength(maxImageLength)
{}

SecureBootVerifier::Result SecureBootVerifier::verify(etl::span<std::uint8_t const> image)
{
    if ((_crypto == nullptr) || (_signatureVerifier == nullptr) || (_counterStorage == nullptr))
    {
        return Result::NotConfigured;
    }

    ImageHeader header;
    etl::span<std::uint8_t const> payload;
    switch (ImageHeader::parse(image, _maxImageLength, header, payload))
    {
        case HeaderResult::Ok:
        {
            break;
        }
        case HeaderResult::ImageTooLarge:
        {
            return Result::ImageTooLarge;
        }
        case HeaderResult::InvalidHeader:
        default:
        {
            return Result::InvalidHeader;
        }
    }

    etl::array<std::uint8_t, ImageHeader::HASH_LENGTH> digest{};
    if (!_crypto->sha256(payload.data(), payload.size(), digest.data()))
    {
        return Result::NotConfigured;
    }

    if (!hashMatches(digest, header.imageHash))
    {
        return Result::HashMismatch;
    }

    if (!_signatureVerifier->verify(digest, header.signature))
    {
        return Result::SignatureInvalid;
    }

    std::uint32_t storedCounter = 0U;
    if (!_counterStorage->read(storedCounter))
    {
        return Result::NotConfigured;
    }

    if (header.antiRollbackCounter < storedCounter)
    {
        return Result::RollbackDetected;
    }

    if ((header.antiRollbackCounter > storedCounter)
        && (!_counterStorage->write(header.antiRollbackCounter)))
    {
        return Result::NotConfigured;
    }

    return Result::Ok;
}

} // namespace secureboot
