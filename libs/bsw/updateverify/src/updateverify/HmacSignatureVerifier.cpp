/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <updateverify/HmacSignatureVerifier.h>

namespace updateverify
{

HmacSignatureVerifier::HmacSignatureVerifier(csm::ICryptoService& crypto, csm::KeyHandle key)
: _crypto(crypto), _key(key)
{}

bool HmacSignatureVerifier::verify(
    uint8_t const* data, size_t length, uint8_t const* signature, size_t signatureLength)
{
    if ((signature == nullptr) || (signatureLength != MAC_SIZE))
    {
        return false;
    }
    if ((data == nullptr) && (length != 0U))
    {
        return false;
    }
    return _crypto.macVerify(_key, data, length, signature, signatureLength);
}

} // namespace updateverify
