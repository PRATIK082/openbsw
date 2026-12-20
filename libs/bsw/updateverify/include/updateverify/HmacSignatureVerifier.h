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

#include <csm/Csm.h>
#include <updateverify/ISignatureVerifier.h>

#include <cstddef>
#include <cstdint>

namespace updateverify
{

/**
 * HMAC-SHA256 signature verifier backed by csm::ICryptoService.
 *
 * The key is imported by the caller (typically through KeyM) and referenced by
 * its handle. Verification uses ICryptoService::macVerify, which is required
 * to compare in constant time, and only accepts 32-byte tags.
 *
 * \req SYS-UPD-004 Authenticity check of an update via HMAC-SHA256.
 */
class HmacSignatureVerifier : public ISignatureVerifier
{
public:
    /// Size of an HMAC-SHA256 authentication tag.
    static constexpr size_t MAC_SIZE = 32U;

    HmacSignatureVerifier(csm::ICryptoService& crypto, csm::KeyHandle key);

    /// \return true if \p signature is a valid 32-byte HMAC-SHA256 tag over
    ///         \p data with the configured key.
    bool
    verify(uint8_t const* data, size_t length, uint8_t const* signature, size_t signatureLength)
        override;

private:
    csm::ICryptoService& _crypto;
    csm::KeyHandle _key;
};

} // namespace updateverify
