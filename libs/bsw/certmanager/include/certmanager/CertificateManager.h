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
#include <certmanager/CertificateStore.h>
#include <certmanager/ISignatureVerifier.h>

namespace certmanager
{

/**
 * Certificate chain validation, trust management and revocation.
 *
 * The manager works on a CertificateStore supplied by the caller. A chain is
 * built by following \c issuerId links to \c subjectId records until a
 * CertificateType::Root certificate is reached. The chain is valid when every
 * certificate is inside its validity window, none is revoked, the root is
 * trusted and every signature verifies.
 *
 * Persistence-backed storage is intentionally out of scope; a platform can
 * wrap CertificateStore with an NvM/persistence backend later.
 *
 * \req SYS-CRYPTO-010 Certificate chain validation up to a trusted root.
 * \req SYS-CRYPTO-011 Certificate revocation handling.
 * \req SYS-CRYPTO-012 Certificate validity period checking.
 * \trace TEST: CertificateManagerTest (libs/bsw/certmanager/test)
 */
class CertificateManager
{
public:
    CertificateManager(CertificateStore& store, ISignatureVerifier& verifier);

    CertificateManager(CertificateManager const&)            = delete;
    CertificateManager& operator=(CertificateManager const&) = delete;

    /// Check the validity period of \p certId at \p nowMs.
    /// The window is inclusive: [notBeforeMs, notAfterMs].
    Result checkValidity(uint16_t certId, uint64_t nowMs) const;

    /// Build the chain from \p leafId up to a root into \p chain.
    /// \return BufferTooSmall if the chain does not fit into \p chain.
    Result buildChain(uint16_t leafId, CertificateChain& chain) const;

    /// Build the chain into a caller supplied buffer.
    /// \param chainLength Receives the number of ids written; on failure it
    ///        contains the number of ids written before the error.
    Result buildChain(uint16_t leafId, uint16_t* chain, size_t capacity, size_t& chainLength) const;

    /// Fully validate the chain of \p leafId at \p nowMs: chain completeness,
    /// validity periods, revocation, trusted root and signatures.
    Result validateChain(uint16_t leafId, uint64_t nowMs) const;

    /// Mark \p certId as revoked.
    Result revoke(uint16_t certId, RevocationReason reason);

    /// True if \p certId is revoked.
    bool isRevoked(uint16_t certId) const;

    /// Number of revocation entries.
    size_t revocationCount() const { return revocations_.size(); }

    /// Remove all revocation entries.
    void clearRevocations() { revocations_.clear(); }

    /// Trust \p certId as a chain root.
    Result addTrustedRoot(uint16_t certId);

    /// Stop trusting \p certId.
    Result removeTrustedRoot(uint16_t certId);

    /// True if \p certId is a trusted root.
    bool isTrustedRoot(uint16_t certId) const;

    /// Number of trusted roots.
    size_t trustedRootCount() const { return trustedRoots_.size(); }

    /// Remove all trusted roots.
    void clearTrustedRoots() { trustedRoots_.clear(); }

private:
    CertificateStore* store_;
    ISignatureVerifier* verifier_;
    etl::vector<uint16_t, MAX_TRUSTED_ROOTS> trustedRoots_{};
    etl::vector<RevocationEntry, MAX_REVOCATIONS> revocations_{};
};

} // namespace certmanager
