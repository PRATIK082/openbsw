/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <updateverify/BankedFlashUpdateWriter.h>

#include <persistence/Crc.h>

namespace updateverify
{

BankedFlashUpdateWriter::BankedFlashUpdateWriter(
    UpdateVerifier& verifier, flashtransfer::BankedFlashManager& flashManager)
: _verifier(verifier), _flashManager(flashManager)
{}

BankedFlashUpdateWriter::Status BankedFlashUpdateWriter::apply(
    UpdateManifest const& manifest, uint8_t const* image, size_t imageLength)
{
    _lastVerification = _verifier.verify(manifest, image, imageLength);
    if (_lastVerification != UpdateVerifier::Result::Ok)
    {
        return Status::VerificationFailed;
    }

    flashtransfer::BankedFlashManager::BankRange const inactive
        = _flashManager.getInactiveBankRange();
    if ((inactive.size == 0U) || (imageLength > inactive.size))
    {
        return Status::FlashError;
    }

    flashtransfer::BankedFlashManager::BankRange range{};
    if (!_flashManager.beginUpdate(range))
    {
        return Status::FlashError;
    }

    uint32_t const length = static_cast<uint32_t>(imageLength);
    if (!_flashManager.writeImage(range.address, image, length))
    {
        _flashManager.abortUpdate();
        return Status::FlashError;
    }

    uint32_t const imageCrc = persistence::crc32Ieee(image, imageLength);
    if (!_flashManager.commitUpdate(imageCrc, manifest.antiRollbackCounter))
    {
        _flashManager.abortUpdate();
        return Status::FlashError;
    }

    if (!_flashManager.validateUpdate())
    {
        (void)_flashManager.rollback();
        return Status::FlashError;
    }
    return Status::Ok;
}

} // namespace updateverify
