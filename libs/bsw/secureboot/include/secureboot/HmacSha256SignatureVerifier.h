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

#include <cstddef>

#include <csm/Csm.h>
#include <secureboot/ISignatureVerifier.h>

namespace secureboot
{

/// Reference signature verifier based on HMAC-SHA256.
///
/// This is a symmetric reference implementation backed by the CSM crypto
/// service. It is intended for tests and bring-up; a production system should
/// plug in an asymmetric verifier (ECDSA/RSA) instead.
class HmacSha256SignatureVerifier final : public ISignatureVerifier
{
public:
    static constexpr std::size_t MAC_LENGTH = 32U;

    HmacSha256SignatureVerifier(csm::ICryptoService& crypto, csm::KeyHandle key);

    bool
    verify(etl::span<std::uint8_t const> hash, etl::span<std::uint8_t const> signature) override;

private:
    csm::ICryptoService& _crypto;
    csm::KeyHandle _key;
};

} // namespace secureboot
