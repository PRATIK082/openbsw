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

#include <certmanager/Certificate.h>

namespace certmanager
{

/**
 * Verifies that \p subject was signed by \p issuer.
 *
 * Implementations are injected into CertificateManager so that the validation
 * policy is independent of the cryptographic backend.
 */
class ISignatureVerifier
{
public:
    virtual ~ISignatureVerifier() = default;

    /// \return true if the signature of \p subject is valid for \p issuer.
    virtual bool verify(Certificate const& subject, Certificate const& issuer) = 0;
};

} // namespace certmanager
