/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#pragma once

#include "uds/services/securityaccess/SecurityAccess.h"

#include <etl/array.h>
#include <etl/delegate.h>

#include <cstddef>
#include <cstdint>

namespace keym
{
class KeyM;
} // namespace keym

namespace csm
{
class ICryptoService;
} // namespace csm

namespace uds
{
/**
 * UDS SecurityAccess (0x27) implementation backed by KeyM and Csm.
 *
 * Odd subfunctions request a seed, the following even subfunction sends the
 * key (ISO 14229). Every level pair is configured with a KeyM key id via
 * setLevelKey(). The expected key is the truncated HMAC-SHA256 of the pending
 * seed (optionally extended by the tester address) computed with the key
 * imported from KeyM.
 *
 * The default seed generator is deterministic and only suitable for tests;
 * inject a random source with setSeedGenerator() in production. Lockout
 * handling needs a millisecond time source (setTimeProvider()); without one a
 * lockout stays active until resetFailedAttempts() is called.
 *
 * \req SYS-UDS-004 Security access (0x27) software seed/key check.
 * \trace TEST: HmacSecurityAccessTest (libs/bsw/uds/test)
 */
class HmacSecurityAccess : public SecurityAccess
{
public:
    /// Number of seed/key level pairs (subfunctions 0x01/0x02 ... 0x0F/0x10).
    static uint8_t const MAX_LEVELS = 8U;

    /// Length of the truncated HMAC-SHA256 key expected from the tester.
    static uint8_t const KEY_LENGTH = 4U;

    /// Fills \p length bytes of seed material.
    using SeedGenerator = ::etl::delegate<void(uint8_t* seed, size_t length)>;
    /// Returns a free-running millisecond counter.
    using TimeProvider = ::etl::delegate<uint32_t()>;

    HmacSecurityAccess(
        keym::KeyM& keyM,
        csm::ICryptoService& crypto,
        DiagSession::DiagSessionMask mask);

    /**
     * Assign the KeyM key id used for a security level.
     * \param level requestSeed subfunction (odd). An even value selects the
     *              preceding odd level.
     * \param keyId KeyM key id, 0 disables the level.
     * \return false if \p level is 0 or above 2 * MAX_LEVELS.
     */
    bool setLevelKey(uint8_t level, uint16_t keyId);

    /// Number of failed key attempts before a lockout starts (default 3).
    void setMaxAttempts(uint8_t maxAttempts);

    /// Lockout duration in milliseconds (default 10000).
    void setLockoutDelay(uint32_t delayMs);

    /// Replace the seed source.
    void setSeedGenerator(SeedGenerator generator);

    /// Provide the millisecond time source used for lockout handling.
    void setTimeProvider(TimeProvider provider);

    /// Include the tester address in the MAC input (default false).
    void setIncludeEcuIdInMac(bool include);

    /// Clear the failed-attempt counter and any active lockout.
    void resetFailedAttempts();

protected:
    DiagReturnCode::Type process(
        IncomingDiagConnection& connection,
        uint8_t const* request,
        uint16_t requestLength) override;

private:
    struct LevelState
    {
        ::etl::array<uint8_t, RANDOM_LENGTH> seed{};
        uint16_t keyId{0U};
        bool seedPending{false};
    };

    void defaultSeedGenerator(uint8_t* seed, size_t length);

    static bool constantTimeEqual(uint8_t const* left, uint8_t const* right, size_t length);

    LevelState* getLevelState(uint8_t level);
    DiagReturnCode::Type checkLockout();
    bool isLockoutExpired() const;
    uint32_t nowMs() const;
    void clearPendingSeeds();

    DiagReturnCode::Type handleRequestSeed(
        IncomingDiagConnection& connection, LevelState& levelState, uint8_t subFunction);
    DiagReturnCode::Type handleSendKey(
        IncomingDiagConnection& connection,
        uint8_t const* request,
        uint16_t requestLength,
        LevelState& levelState,
        uint8_t subFunction);

    keym::KeyM& _keyM;
    csm::ICryptoService& _crypto;
    LevelState _levels[MAX_LEVELS];
    SeedGenerator _seedGenerator;
    TimeProvider _timeProvider;
    uint32_t _seedState;
    uint32_t _lockoutDelayMs;
    uint32_t _lockoutEndMs;
    uint8_t _maxAttempts;
    uint8_t _failedAttempts;
    bool _includeEcuIdInMac;
};

} // namespace uds
