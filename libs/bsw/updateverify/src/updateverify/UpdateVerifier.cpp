/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <updateverify/UpdateVerifier.h>

namespace updateverify
{

UpdateVerifier::UpdateVerifier(
    csm::ICryptoService& crypto,
    ISignatureVerifier& signatureVerifier,
    IRollbackCounterStorage& rollbackStorage)
{
    configure(crypto, signatureVerifier, rollbackStorage);
}

void UpdateVerifier::configure(
    csm::ICryptoService& crypto,
    ISignatureVerifier& signatureVerifier,
    IRollbackCounterStorage& rollbackStorage)
{
    _crypto            = &crypto;
    _signatureVerifier = &signatureVerifier;
    _rollbackStorage   = &rollbackStorage;
}

bool UpdateVerifier::isConfigured() const
{
    return (_crypto != nullptr) && (_signatureVerifier != nullptr) && (_rollbackStorage != nullptr);
}

void UpdateVerifier::setMaxImageSize(uint32_t maxImageSize) { _maxImageSize = maxImageSize; }

void UpdateVerifier::setExpectedTargetId(uint32_t targetId)
{
    _expectedTargetId    = targetId;
    _hasExpectedTargetId = true;
}

bool UpdateVerifier::constantTimeEqual(uint8_t const* left, uint8_t const* right, size_t length)
{
    uint8_t difference = 0U;
    for (size_t i = 0U; i < length; ++i)
    {
        difference |= static_cast<uint8_t>(left[i] ^ right[i]);
    }
    return difference == 0U;
}

UpdateVerifier::Result
UpdateVerifier::verify(UpdateManifest const& manifest, uint8_t const* image, size_t imageLength)
{
    if (!isConfigured())
    {
        return Result::NotConfigured;
    }
    if (!manifest.isSupportedFormat())
    {
        return Result::InvalidManifest;
    }
    if ((image == nullptr) || (imageLength == 0U))
    {
        return Result::InvalidManifest;
    }
    if (imageLength > _maxImageSize)
    {
        return Result::ImageTooLarge;
    }
    if (manifest.imageLength != imageLength)
    {
        return Result::InvalidManifest;
    }
    if (_hasExpectedTargetId && (manifest.targetId != _expectedTargetId))
    {
        return Result::TargetMismatch;
    }

    uint8_t digest[HASH_SIZE] = {};
    if (!_crypto->sha256(image, imageLength, digest))
    {
        return Result::HashMismatch;
    }
    if (!constantTimeEqual(digest, manifest.imageHash, HASH_SIZE))
    {
        return Result::HashMismatch;
    }

    uint8_t signedRegion[UpdateManifest::FIXED_SIZE] = {};
    if (manifest.serializeSignedRegion(signedRegion, sizeof(signedRegion))
        != UpdateManifest::FIXED_SIZE)
    {
        return Result::InvalidManifest;
    }
    if (!_signatureVerifier->verify(
            signedRegion, sizeof(signedRegion), manifest.signature, manifest.signatureLength))
    {
        return Result::SignatureInvalid;
    }

    uint32_t storedCounter = 0U;
    if (!_rollbackStorage->read(storedCounter))
    {
        return Result::NotConfigured;
    }
    if (manifest.antiRollbackCounter <= storedCounter)
    {
        return Result::RollbackDetected;
    }
    if (!_rollbackStorage->write(manifest.antiRollbackCounter))
    {
        return Result::NotConfigured;
    }
    return Result::Ok;
}

} // namespace updateverify
