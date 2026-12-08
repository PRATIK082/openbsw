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

#include <cstddef>
#include <cstdint>

#include <etl/vector.h>

namespace certmanager
{

/// Maximum number of certificates held by a CertificateStore.
static constexpr size_t MAX_CERTIFICATES = 8U;

/// Maximum size of the encoded (DER/PEM) certificate data.
static constexpr size_t MAX_CERTIFICATE_SIZE = 1024U;

/// Maximum size of a stored certificate signature.
static constexpr size_t MAX_SIGNATURE_SIZE = 64U;

/// Maximum number of trusted root certificates.
static constexpr size_t MAX_TRUSTED_ROOTS = 8U;

/// Maximum number of revocation entries.
static constexpr size_t MAX_REVOCATIONS = 16U;

/// Role of a certificate within a chain.
enum class CertificateType : uint8_t
{
    Root,
    Intermediate,
    Leaf,
    Device
};

/// Outcome of a certificate management operation.
enum class Result : uint8_t
{
    Ok,
    NotFound,
    Expired,
    NotYetValid,
    ChainIncomplete,
    UntrustedRoot,
    Revoked,
    SignatureInvalid,
    BufferTooSmall,
    InvalidArgument,
    AlreadyExists,
    Full
};

/// Reason recorded when a certificate is revoked.
enum class RevocationReason : uint8_t
{
    Unspecified,
    KeyCompromise,
    CaCompromise,
    AffiliationChanged,
    Superseded,
    CessationOfOperation
};

/**
 * Metadata of a certificate.
 *
 * \c id is the handle used by the store and must be non-zero. \c issuerId is the
 * \c subjectId of the issuing certificate (0 for a self-signed root) and
 * \c subjectId identifies the subject. \c publicKeyId refers to a key known to
 * the signature verifier (for example a csm::KeyHandle id).
 */
struct CertificateInfo
{
    uint16_t id{0U};
    CertificateType type{CertificateType::Leaf};
    uint16_t issuerId{0U};
    uint16_t subjectId{0U};
    uint32_t serial{0U};
    uint64_t notBeforeMs{0U};
    uint64_t notAfterMs{0U};
    uint16_t publicKeyId{0U};
};

/// A certificate record: metadata plus the encoded certificate and signature.
struct Certificate
{
    CertificateInfo info{};
    etl::vector<uint8_t, MAX_CERTIFICATE_SIZE> der{};
    etl::vector<uint8_t, MAX_SIGNATURE_SIZE> signature{};
};

/// Chain of certificate ids, ordered from the leaf to the root.
using CertificateChain = etl::vector<uint16_t, MAX_CERTIFICATES>;

/// A revocation entry for a certificate id.
struct RevocationEntry
{
    uint16_t certId{0U};
    RevocationReason reason{RevocationReason::Unspecified};
};

} // namespace certmanager
