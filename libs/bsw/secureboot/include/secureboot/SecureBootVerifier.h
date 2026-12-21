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
 * \ingroup secureboot
 * \req SYS-MW-013 Secure boot image verification with rollback protection.
 * \trace TEST: SecureBootVerifierTest (libs/bsw/secureboot/test)
 */

#pragma once

#include <cstddef>
#include <cstdint>

#include <csm/Csm.h>
#include <etl/span.h>
#include <secureboot/IRollbackCounterStorage.h>
#include <secureboot/ISignatureVerifier.h>

namespace secureboot
{

/// Verifies a signed boot image before it is started.
///
/// The verifier checks the header, the SHA-256 hash of the payload, the
/// signature over that hash and the anti-rollback counter. On success the
/// stored counter is raised to the image counter.
class SecureBootVerifier
{
public:
    static constexpr std::size_t DEFAULT_MAX_IMAGE_LENGTH = 16U * 1024U * 1024U;

    enum class Result : std::uint8_t
    {
        Ok,               ///< Image is authentic and may be started.
        InvalidHeader,    ///< Malformed or truncated header.
        HashMismatch,     ///< Payload does not match the hash in the header.
        SignatureInvalid, ///< Signature does not match the image hash.
        RollbackDetected, ///< Image counter is older than the stored counter.
        ImageTooLarge,    ///< Declared image exceeds the configured limit.
        NotConfigured     ///< A dependency is missing or failed.
    };

    SecureBootVerifier() = default;

    SecureBootVerifier(
        csm::ICryptoService& crypto,
        ISignatureVerifier& signatureVerifier,
        IRollbackCounterStorage& counterStorage,
        std::size_t maxImageLength = DEFAULT_MAX_IMAGE_LENGTH);

    /// Verify a complete serialized image.
    Result verify(etl::span<std::uint8_t const> image);

private:
    csm::ICryptoService* _crypto{nullptr};
    ISignatureVerifier* _signatureVerifier{nullptr};
    IRollbackCounterStorage* _counterStorage{nullptr};
    std::size_t _maxImageLength{DEFAULT_MAX_IMAGE_LENGTH};
};

} // namespace secureboot
