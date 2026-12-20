/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <certmanager/CsmSignatureVerifier.h>

namespace certmanager
{

CsmSignatureVerifier::CsmSignatureVerifier(csm::ICryptoService& crypto) : crypto_(&crypto) {}

bool CsmSignatureVerifier::verify(Certificate const& subject, Certificate const& issuer)
{
    if (issuer.info.publicKeyId == 0U)
    {
        return false;
    }
    if (subject.der.empty() || subject.signature.empty())
    {
        return false;
    }
    csm::KeyHandle const key{issuer.info.publicKeyId};
    return crypto_->macVerify(
        key,
        subject.der.data(),
        subject.der.size(),
        subject.signature.data(),
        subject.signature.size());
}

} // namespace certmanager
