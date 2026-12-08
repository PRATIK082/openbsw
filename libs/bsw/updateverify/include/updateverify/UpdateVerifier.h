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
#include <updateverify/IRollbackCounterStorage.h>
#include <updateverify/ISignatureVerifier.h>
#include <updateverify/UpdateManifest.h>

#include <cstddef>
#include <cstdint>

namespace updateverify
{

/**
 * Verifies a signed firmware update before it is programmed.
 *
 * A manifest is accepted only if all of the following hold:
 * - it is well formed (magic, format version, signature length),
 * - the image length matches the manifest and stays within the configured
 *   maximum,
 * - the optional expected target id matches,
 * - the SHA-256 of the image matches imageHash,
 * - the signature over the manifest header is valid,
 * - antiRollbackCounter is strictly greater than the stored counter.
 *
 * Only after every check passed is the new counter persisted. A rejected
 * update therefore never advances the counter. If the counter cannot be read
 * or written, or the verifier was not fully configured, NotConfigured is
 * returned and the update is not accepted (fail closed).
 *
 * Design decisions:
 * - Collaborators are injected as interfaces so flash, crypto and storage can
 *   be replaced without touching the verifier.
 * - The verifier is allocation-free and works on caller-owned buffers.
 * - The default constructor leaves the verifier unconfigured so that
 *   misconfiguration is detectable at runtime instead of being undefined
 *   behaviour.
 *
 * \req SYS-UPD-001 Validate the integrity, authenticity and freshness of a
 *      firmware update before it is activated.
 */
class UpdateVerifier
{
public:
    /// Outcome of verify().
    enum class Result : uint8_t
    {
        Ok,               ///< Update accepted and counter persisted.
        InvalidManifest,  ///< Malformed manifest or image length mismatch.
        HashMismatch,     ///< SHA-256 of the image does not match the manifest.
        SignatureInvalid, ///< Signature over the manifest is not valid.
        RollbackDetected, ///< Counter is not newer than the persisted one.
        ImageTooLarge,    ///< Image exceeds the configured maximum.
        TargetMismatch,   ///< targetId differs from the expected target.
        NotConfigured,    ///< Verifier or a required collaborator is missing/failed.
    };

    /// Value for setMaxImageSize() that disables the size limit.
    static constexpr uint32_t UNLIMITED_IMAGE_SIZE = 0xFFFFFFFFU;

    UpdateVerifier() = default;

    UpdateVerifier(
        csm::ICryptoService& crypto,
        ISignatureVerifier& signatureVerifier,
        IRollbackCounterStorage& rollbackStorage);

    UpdateVerifier(UpdateVerifier const&)            = delete;
    UpdateVerifier& operator=(UpdateVerifier const&) = delete;

    /// Bind all collaborators. Until this is called, verify() returns
    /// NotConfigured.
    void configure(
        csm::ICryptoService& crypto,
        ISignatureVerifier& signatureVerifier,
        IRollbackCounterStorage& rollbackStorage);

    bool isConfigured() const;

    /// Reject images larger than \p maxImageSize bytes. Defaults to
    /// UNLIMITED_IMAGE_SIZE.
    void setMaxImageSize(uint32_t maxImageSize);

    uint32_t getMaxImageSize() const { return _maxImageSize; }

    /// Require manifests to carry \p targetId.
    void setExpectedTargetId(uint32_t targetId);

    void clearExpectedTargetId() { _hasExpectedTargetId = false; }

    bool hasExpectedTargetId() const { return _hasExpectedTargetId; }

    /// Verify \p manifest against \p image.
    ///
    /// On success the manifest counter is persisted through the rollback
    /// storage. On any failure neither the image nor the counter is modified.
    Result verify(UpdateManifest const& manifest, uint8_t const* image, size_t imageLength);

private:
    static bool constantTimeEqual(uint8_t const* left, uint8_t const* right, size_t length);

    csm::ICryptoService* _crypto{nullptr};
    ISignatureVerifier* _signatureVerifier{nullptr};
    IRollbackCounterStorage* _rollbackStorage{nullptr};
    uint32_t _maxImageSize{UNLIMITED_IMAGE_SIZE};
    uint32_t _expectedTargetId{0U};
    bool _hasExpectedTargetId{false};
};

} // namespace updateverify
