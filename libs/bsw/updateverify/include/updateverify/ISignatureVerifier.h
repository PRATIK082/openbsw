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
 * \ingroup updateverify
 */

#pragma once

#include <cstddef>
#include <cstdint>

namespace updateverify
{

/**
 * Verifies the signature of an update manifest.
 *
 * Implementations must compare authentication tags in constant time and must
 * not allocate memory. Asymmetric schemes (e.g. Ed25519) can be plugged in
 * without changing UpdateVerifier.
 */
class ISignatureVerifier
{
public:
    virtual ~ISignatureVerifier() = default;

    /// Verify \p signature over \p data.
    ///
    /// \param data           signed bytes (the manifest header including the
    ///                       signature length field)
    /// \param length         size of \p data
    /// \param signature      raw signature bytes from the manifest
    /// \param signatureLength size of \p signature
    /// \return true only if the signature is valid for \p data
    virtual bool
    verify(uint8_t const* data, size_t length, uint8_t const* signature, size_t signatureLength)
        = 0;
};

} // namespace updateverify
