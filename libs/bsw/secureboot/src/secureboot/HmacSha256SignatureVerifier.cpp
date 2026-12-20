/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <secureboot/HmacSha256SignatureVerifier.h>

#include <secureboot/ImageHeader.h>

namespace secureboot
{

HmacSha256SignatureVerifier::HmacSha256SignatureVerifier(
    csm::ICryptoService& crypto, csm::KeyHandle key)
: _crypto(crypto), _key(key)
{}

bool HmacSha256SignatureVerifier::verify(
    etl::span<std::uint8_t const> hash, etl::span<std::uint8_t const> signature)
{
    if ((hash.size() != ImageHeader::HASH_LENGTH) || (signature.size() != MAC_LENGTH))
    {
        return false;
    }

    return _crypto.macVerify(_key, hash.data(), hash.size(), signature.data(), signature.size());
}

} // namespace secureboot
