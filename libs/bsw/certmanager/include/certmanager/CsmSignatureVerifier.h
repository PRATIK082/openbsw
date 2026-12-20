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
 * \ingroup certmanager
 */

#pragma once

#include <certmanager/ISignatureVerifier.h>

#include <csm/Csm.h>

namespace certmanager
{

/**
 * Signature verifier backed by a csm::ICryptoService.
 *
 * The certificate signature is verified as an HMAC-SHA256 over the encoded
 * certificate data using the issuer's \c publicKeyId as the csm key handle id.
 * This is a reference implementation for testing, not production-grade
 * certificate signature checking.
 *
 * \req SYS-CRYPTO-009 Certificate signature verification through the crypto
 * service.
 */
class CsmSignatureVerifier final : public ISignatureVerifier
{
public:
    explicit CsmSignatureVerifier(csm::ICryptoService& crypto);

    bool verify(Certificate const& subject, Certificate const& issuer) override;

private:
    csm::ICryptoService* crypto_;
};

} // namespace certmanager
