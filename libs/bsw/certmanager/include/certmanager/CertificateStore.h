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

#include <certmanager/Certificate.h>

namespace certmanager
{

/**
 * Bounded, heap-free certificate storage.
 *
 * The store keeps at most MAX_CERTIFICATES records. Pointers returned by the
 * lookup functions remain valid until the next modifying operation.
 *
 * \req SYS-CRYPTO-008 Bounded certificate storage without dynamic allocation.
 */
class CertificateStore
{
public:
    CertificateStore() = default;

    /// Add a fully populated certificate record.
    Result addCertificate(Certificate const& certificate);

    /// Add a certificate from raw encoded data.
    /// \param der Encoded certificate data, copied into the store.
    /// \param derLength Number of bytes in \p der; must not exceed MAX_CERTIFICATE_SIZE.
    /// \param signature Optional signature bytes, copied into the store.
    /// \param signatureLength Number of bytes in \p signature; must not exceed
    ///        MAX_SIGNATURE_SIZE.
    Result addCertificate(
        CertificateInfo const& info,
        uint8_t const* der,
        size_t derLength,
        uint8_t const* signature = nullptr,
        size_t signatureLength   = 0U);

    /// Remove the certificate with \p id.
    Result removeCertificate(uint16_t id);

    /// Look up a certificate by id. Returns nullptr if it is not stored.
    Certificate const* getCertificate(uint16_t id) const;

    /// Find the first certificate of \p type. Returns nullptr if there is none.
    Certificate const* findByType(CertificateType type) const;

    /// Find the first certificate whose subject is \p subjectId.
    Certificate const* findBySubjectId(uint16_t subjectId) const;

    /// Number of stored certificates.
    size_t count() const { return certificates_.size(); }

    /// True if no certificate is stored.
    bool empty() const { return certificates_.empty(); }

    /// Remove all certificates.
    void clear() { certificates_.clear(); }

private:
    etl::vector<Certificate, MAX_CERTIFICATES> certificates_{};
};

} // namespace certmanager
