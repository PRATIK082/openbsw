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
 */

#pragma once

#include <cstdint>

#include <etl/span.h>

namespace secureboot
{

/// Verifies the signature of a boot image.
///
/// Implementations may use a symmetric MAC (see HmacSha256SignatureVerifier),
/// or an asymmetric scheme such as ECDSA or RSA.
class ISignatureVerifier
{
public:
    virtual ~ISignatureVerifier() = default;

    /// Verify \p signature over the image \p hash.
    ///
    /// \param hash      32-byte SHA-256 digest of the image payload.
    /// \param signature Signature bytes, encoding is backend-specific.
    /// \return true if the signature is valid.
    virtual bool verify(etl::span<std::uint8_t const> hash, etl::span<std::uint8_t const> signature)
        = 0;
};

} // namespace secureboot
