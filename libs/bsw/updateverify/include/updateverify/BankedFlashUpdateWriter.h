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

#include <flashtransfer/BankedFlashManager.h>
#include <updateverify/UpdateManifest.h>
#include <updateverify/UpdateVerifier.h>

#include <cstddef>
#include <cstdint>

namespace updateverify
{

/**
 * Adapter that hands a verified update image to flashtransfer.
 *
 * The image is programmed into the inactive bank through
 * BankedFlashManager, committed with its CRC-32 and activated only after the
 * banked manager validated it. Verification happens first: a rejected
 * manifest or image leaves flash untouched. The anti-rollback counter is
 * persisted by UpdateVerifier before programming, so a failed flash operation
 * burns a counter but can never activate unverified code.
 *
 * \req SYS-UPD-005 Program an accepted update into the inactive bank and
 *      activate it only after validation.
 */
class BankedFlashUpdateWriter
{
public:
    /// Outcome of apply().
    enum class Status : uint8_t
    {
        Ok,                 ///< Image programmed and bank activated.
        VerificationFailed, ///< UpdateVerifier rejected the update.
        FlashError,         ///< Programming, commit or validation failed.
    };

    BankedFlashUpdateWriter(
        UpdateVerifier& verifier, flashtransfer::BankedFlashManager& flashManager);

    BankedFlashUpdateWriter(BankedFlashUpdateWriter const&)            = delete;
    BankedFlashUpdateWriter& operator=(BankedFlashUpdateWriter const&) = delete;

    /// Verify \p manifest against \p image and, only if accepted, program the
    /// image into the inactive bank and activate it.
    Status apply(UpdateManifest const& manifest, uint8_t const* image, size_t imageLength);

    /// Detailed verification result of the last apply() call.
    UpdateVerifier::Result getLastVerificationResult() const { return _lastVerification; }

private:
    UpdateVerifier& _verifier;
    flashtransfer::BankedFlashManager& _flashManager;
    UpdateVerifier::Result _lastVerification{UpdateVerifier::Result::NotConfigured};
};

} // namespace updateverify
