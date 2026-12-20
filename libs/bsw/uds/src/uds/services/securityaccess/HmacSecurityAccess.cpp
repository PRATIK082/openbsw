/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include "uds/services/securityaccess/HmacSecurityAccess.h"

#include "csm/Csm.h"
#include "keym/KeyM.h"
#include "uds/connection/IncomingDiagConnection.h"
#include "uds/connection/PositiveResponse.h"

#include <etl/span.h>

namespace uds
{
namespace
{
uint32_t const SEED_LCG_MULTIPLIER = 1664525U;
uint32_t const SEED_LCG_INCREMENT  = 1013904223U;

uint32_t const DEFAULT_LOCKOUT_DELAY_MS = 10000U;
uint8_t const DEFAULT_MAX_ATTEMPTS      = 3U;

uint8_t const REQUEST_SEED_BIT = 0x01U;
uint8_t const SUBFUNCTION_MASK = 0x7FU;
uint8_t const ECU_ID_LENGTH    = 2U;
} // namespace

uint8_t const HmacSecurityAccess::MAX_LEVELS;
uint8_t const HmacSecurityAccess::KEY_LENGTH;

HmacSecurityAccess::HmacSecurityAccess(
    keym::KeyM& keyM, csm::ICryptoService& crypto, DiagSession::DiagSessionMask const mask)
: SecurityAccess(mask)
, _keyM(keyM)
, _crypto(crypto)
, _levels()
, _seedGenerator(
      SeedGenerator::create<HmacSecurityAccess, &HmacSecurityAccess::defaultSeedGenerator>(*this))
, _timeProvider()
, _seedState(0x12345678U)
, _lockoutDelayMs(DEFAULT_LOCKOUT_DELAY_MS)
, _lockoutEndMs(0U)
, _maxAttempts(DEFAULT_MAX_ATTEMPTS)
, _failedAttempts(0U)
, _includeEcuIdInMac(false)
{
    enableSuppressPositiveResponse();
}

bool HmacSecurityAccess::setLevelKey(uint8_t const level, uint16_t const keyId)
{
    LevelState* const levelState = getLevelState(level);
    if (levelState == nullptr)
    {
        return false;
    }
    levelState->keyId = keyId;
    return true;
}

void HmacSecurityAccess::setMaxAttempts(uint8_t const maxAttempts)
{
    _maxAttempts = (maxAttempts == 0) ? 1U : maxAttempts;
}

void HmacSecurityAccess::setLockoutDelay(uint32_t const delayMs) { _lockoutDelayMs = delayMs; }

void HmacSecurityAccess::setSeedGenerator(SeedGenerator const generator)
{
    if (generator.is_valid())
    {
        _seedGenerator = generator;
    }
}

void HmacSecurityAccess::setTimeProvider(TimeProvider const provider) { _timeProvider = provider; }

void HmacSecurityAccess::setIncludeEcuIdInMac(bool const include)
{
    _includeEcuIdInMac = include;
}

void HmacSecurityAccess::resetFailedAttempts()
{
    _failedAttempts = 0U;
    _lockoutEndMs   = 0U;
}

DiagReturnCode::Type HmacSecurityAccess::process(
    IncomingDiagConnection& connection,
    uint8_t const* const request,
    uint16_t const requestLength)
{
    fCurrentEcuId = connection.sourceAddress;

    if (requestLength == 0)
    {
        return DiagReturnCode::ISO_INVALID_FORMAT;
    }

    uint8_t const subFunction = static_cast<uint8_t>(request[0] & SUBFUNCTION_MASK);
    if (subFunction == 0)
    {
        return DiagReturnCode::ISO_SUBFUNCTION_NOT_SUPPORTED;
    }

    LevelState* const levelState = getLevelState(subFunction);
    if (levelState == nullptr)
    {
        return DiagReturnCode::ISO_SUBFUNCTION_NOT_SUPPORTED;
    }

    if ((subFunction & REQUEST_SEED_BIT) != 0)
    {
        return handleRequestSeed(connection, *levelState, subFunction);
    }
    return handleSendKey(connection, request, requestLength, *levelState, subFunction);
}

DiagReturnCode::Type HmacSecurityAccess::handleRequestSeed(
    IncomingDiagConnection& connection, LevelState& levelState, uint8_t const subFunction)
{
    DiagReturnCode::Type const lockoutResult = checkLockout();
    if (lockoutResult != DiagReturnCode::OK)
    {
        return lockoutResult;
    }

    if ((levelState.keyId == 0U) || (!_seedGenerator.is_valid()))
    {
        return DiagReturnCode::ISO_CONDITIONS_NOT_CORRECT;
    }

    PositiveResponse& response = connection.releaseRequestGetResponse();
    if (response.getMaximumLength() < (static_cast<size_t>(RANDOM_LENGTH) + 1U))
    {
        return DiagReturnCode::ISO_RESPONSE_TOO_LONG;
    }

    levelState.seed.fill(0U);
    _seedGenerator(levelState.seed.data(), levelState.seed.size());
    levelState.seedPending = true;

    // Keep the state exposed by the SecurityAccess base class in sync.
    fSeed               = levelState.seed;
    fSecurityAccessType = subFunction;

    (void)response.appendUint8(subFunction);
    (void)response.appendData(levelState.seed.data(), levelState.seed.size());
    (void)connection.sendPositiveResponseInternal(
        static_cast<uint16_t>(response.getLength()), *this);
    return DiagReturnCode::OK;
}

DiagReturnCode::Type HmacSecurityAccess::handleSendKey(
    IncomingDiagConnection& connection,
    uint8_t const* const request,
    uint16_t const requestLength,
    LevelState& levelState,
    uint8_t const subFunction)
{
    DiagReturnCode::Type const lockoutResult = checkLockout();
    if (lockoutResult != DiagReturnCode::OK)
    {
        return lockoutResult;
    }

    if (!levelState.seedPending)
    {
        return DiagReturnCode::ISO_REQUEST_SEQUENCE_ERROR;
    }

    if (requestLength < (static_cast<uint16_t>(1U) + static_cast<uint16_t>(KEY_LENGTH)))
    {
        return DiagReturnCode::ISO_INVALID_FORMAT;
    }

    if (levelState.keyId == 0U)
    {
        return DiagReturnCode::ISO_CONDITIONS_NOT_CORRECT;
    }

    csm::KeyHandle handle;
    if (_keyM.load(levelState.keyId, handle) != keym::Result::Ok)
    {
        return DiagReturnCode::ISO_CONDITIONS_NOT_CORRECT;
    }

    ::etl::array<uint8_t, RANDOM_LENGTH + ECU_ID_LENGTH> macInput{};
    for (size_t i = 0U; i < levelState.seed.size(); ++i)
    {
        macInput[i] = levelState.seed[i];
    }
    size_t macInputLength = levelState.seed.size();
    if (_includeEcuIdInMac)
    {
        macInput[macInputLength]      = static_cast<uint8_t>(fCurrentEcuId >> 8U);
        macInput[macInputLength + 1U]  = static_cast<uint8_t>(fCurrentEcuId & 0xFFU);
        macInputLength               += ECU_ID_LENGTH;
    }

    uint8_t mac[32] = {};
    bool const macComputed
        = _crypto.hmacSha256(handle, macInput.data(), macInputLength, mac);
    (void)_keyM.release(handle);

    // A seed can be used for exactly one key attempt.
    levelState.seedPending = false;
    levelState.seed.fill(0U);

    if (!macComputed)
    {
        return DiagReturnCode::ISO_CONDITIONS_NOT_CORRECT;
    }

    ::etl::span<uint8_t const> const requestView(request, requestLength);
    ::etl::span<uint8_t const> const keyView = requestView.subspan(1U, KEY_LENGTH);
    if (!constantTimeEqual(mac, keyView.data(), KEY_LENGTH))
    {
        ++_failedAttempts;
        if (_failedAttempts >= _maxAttempts)
        {
            _lockoutEndMs = nowMs() + _lockoutDelayMs;
            clearPendingSeeds();
            return DiagReturnCode::ISO_EXCEEDED_NUMS_OF_ATTEMPTS;
        }
        return DiagReturnCode::ISO_INVALID_KEY;
    }

    _failedAttempts   = 0U;
    _lockoutEndMs     = 0U;
    fAuthenticatedEcu = fCurrentEcuId;

    PositiveResponse& response = connection.releaseRequestGetResponse();
    (void)response.appendUint8(subFunction);
    (void)connection.sendPositiveResponseInternal(
        static_cast<uint16_t>(response.getLength()), *this);
    return DiagReturnCode::OK;
}

HmacSecurityAccess::LevelState* HmacSecurityAccess::getLevelState(uint8_t level)
{
    if (level == 0U)
    {
        return nullptr;
    }
    if ((level & REQUEST_SEED_BIT) == 0U)
    {
        level = static_cast<uint8_t>(level - 1U);
    }
    uint8_t const index = static_cast<uint8_t>((level - 1U) / 2U);
    if (index >= MAX_LEVELS)
    {
        return nullptr;
    }
    return &_levels[index];
}

DiagReturnCode::Type HmacSecurityAccess::checkLockout()
{
    if (_failedAttempts < _maxAttempts)
    {
        return DiagReturnCode::OK;
    }
    if (!isLockoutExpired())
    {
        return DiagReturnCode::ISO_REQUIRED_TIME_DELAY_NOT_EXPIRED;
    }
    _failedAttempts = 0U;
    _lockoutEndMs   = 0U;
    return DiagReturnCode::OK;
}

bool HmacSecurityAccess::isLockoutExpired() const
{
    if (!_timeProvider.is_valid())
    {
        return _lockoutDelayMs == 0U;
    }
    uint32_t const now = _timeProvider();
    return static_cast<int32_t>(now - _lockoutEndMs) >= 0;
}

uint32_t HmacSecurityAccess::nowMs() const
{
    return _timeProvider.is_valid() ? _timeProvider() : 0U;
}

void HmacSecurityAccess::clearPendingSeeds()
{
    for (uint8_t i = 0U; i < MAX_LEVELS; ++i)
    {
        _levels[i].seedPending = false;
        _levels[i].seed.fill(0U);
    }
}

void HmacSecurityAccess::defaultSeedGenerator(uint8_t* const seed, size_t const length)
{
    for (size_t i = 0U; i < length; ++i)
    {
        _seedState = (_seedState * SEED_LCG_MULTIPLIER) + SEED_LCG_INCREMENT;
        seed[i]    = static_cast<uint8_t>(_seedState >> 24U);
    }
}

bool HmacSecurityAccess::constantTimeEqual(
    uint8_t const* const left, uint8_t const* const right, size_t const length)
{
    uint32_t difference = 0U;
    for (size_t i = 0U; i < length; ++i)
    {
        difference |= static_cast<uint32_t>(left[i] ^ right[i]);
    }
    return difference == 0U;
}

} // namespace uds
