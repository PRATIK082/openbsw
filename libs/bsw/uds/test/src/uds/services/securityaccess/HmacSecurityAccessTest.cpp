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
#include "uds/session/ApplicationDefaultSession.h"
#include "uds/session/DiagSessionManagerMock.h"

#include <transport/TransportMessageWithBuffer.h>

#include <etl/array.h>
#include <etl/delegate.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <vector>

namespace
{
using namespace ::testing;
using namespace ::uds;

uint16_t const KEY_ID         = 1U;
uint16_t const TESTER_ADDRESS = 0x10U;

uint8_t const HMAC_KEY[] = {0x00U, 0x01U, 0x02U, 0x03U, 0x04U, 0x05U, 0x06U, 0x07U,
                            0x08U, 0x09U, 0x0AU, 0x0BU, 0x0CU, 0x0DU, 0x0EU, 0x0FU,
                            0x10U, 0x11U, 0x12U, 0x13U, 0x14U, 0x15U, 0x16U, 0x17U,
                            0x18U, 0x19U, 0x1AU, 0x1BU, 0x1CU, 0x1DU, 0x1EU, 0x1FU};

class InMemoryKeyStorage : public keym::IKeyStorage
{
public:
    bool read(uint16_t id, uint8_t* data, uint16_t capacity, uint16_t& length) override
    {
        auto const it = _records.find(id);
        if (it == _records.end())
        {
            return false;
        }
        if (capacity < it->second.size())
        {
            return false;
        }
        for (size_t i = 0U; i < it->second.size(); ++i)
        {
            data[i] = it->second[i];
        }
        length = static_cast<uint16_t>(it->second.size());
        return true;
    }

    bool write(uint16_t id, uint8_t const* data, uint16_t length) override
    {
        _records[id] = std::vector<uint8_t>(data, data + length);
        return true;
    }

    bool erase(uint16_t id) override { return _records.erase(id) > 0U; }

private:
    std::map<uint16_t, std::vector<uint8_t>> _records;
};

class TestableHmacSecurityAccess : public HmacSecurityAccess
{
public:
    TestableHmacSecurityAccess(
        keym::KeyM& keyM, csm::ICryptoService& crypto, DiagSession::DiagSessionMask mask)
    : HmacSecurityAccess(keyM, crypto, mask)
    {}

    using HmacSecurityAccess::process;
};

class HmacSecurityAccessTest : public ::testing::Test
{
public:
    HmacSecurityAccessTest()
    : fCrypto(::csm::SoftwareCryptoService::instance())
    , fKeyM()
    , fSecurity(fKeyM, fCrypto, DiagSession::ALL_SESSIONS())
    , fConnection(::async::CONTEXT_INVALID)
    , fRequestMessage()
    , fRequestBuffer{}
    , fClockMs(0U)
    {
        fKeyM.init(fStorage, fCrypto);
        fRequestMessage.init(fRequestBuffer.data(), fRequestBuffer.size());
        fConnection.requestMessage = &fRequestMessage;
        fConnection.sourceAddress  = TESTER_ADDRESS;
        fSecurity.setTimeProvider(
            HmacSecurityAccess::TimeProvider::
                create<HmacSecurityAccessTest, &HmacSecurityAccessTest::nowMs>(*this));
    }

    uint32_t nowMs() { return fClockMs; }

    void provisionKey(uint16_t const id = KEY_ID)
    {
        EXPECT_EQ(
            keym::Result::Ok,
            fKeyM.provision(id, ::csm::KeyType::HmacSha256, HMAC_KEY, sizeof(HMAC_KEY)));
    }

    ::etl::array<uint8_t, 8> requestSeedAndGet(uint8_t const subFunction = 0x01U)
    {
        uint8_t const request[] = {subFunction};
        EXPECT_EQ(
            DiagReturnCode::OK,
            fSecurity.process(
                fConnection, request, static_cast<uint16_t>(sizeof(request))));
        ::etl::array<uint8_t, 8> seed{};
        for (size_t i = 0U; i < seed.size(); ++i)
        {
            seed[i] = fRequestBuffer[i + 1U];
        }
        return seed;
    }

    DiagReturnCode::Type sendKey(
        ::etl::array<uint8_t, 4> const& key, uint8_t const subFunction = 0x02U)
    {
        uint8_t const request[] = {subFunction, key[0U], key[1U], key[2U], key[3U]};
        return fSecurity.process(
            fConnection, request, static_cast<uint16_t>(sizeof(request)));
    }

    ::etl::array<uint8_t, 4> expectedKey(
        ::etl::array<uint8_t, 8> const& seed,
        bool const withEcuId = false,
        uint16_t const ecuId = 0U)
    {
        uint8_t input[10] = {};
        for (size_t i = 0U; i < seed.size(); ++i)
        {
            input[i] = seed[i];
        }
        size_t length = seed.size();
        if (withEcuId)
        {
            input[length]      = static_cast<uint8_t>(ecuId >> 8U);
            input[length + 1U] = static_cast<uint8_t>(ecuId & 0xFFU);
            length += 2U;
        }

        ::csm::KeyHandle const handle
            = fCrypto.importKey(::csm::KeyType::HmacSha256, HMAC_KEY, sizeof(HMAC_KEY));
        uint8_t mac[32] = {};
        EXPECT_TRUE(fCrypto.hmacSha256(handle, input, length, mac));
        EXPECT_TRUE(fCrypto.destroyKey(handle));

        ::etl::array<uint8_t, 4> key{};
        for (size_t i = 0U; i < key.size(); ++i)
        {
            key[i] = mac[i];
        }
        return key;
    }

protected:
    InMemoryKeyStorage fStorage;
    ::csm::SoftwareCryptoService& fCrypto;
    keym::KeyM fKeyM;
    TestableHmacSecurityAccess fSecurity;
    IncomingDiagConnection fConnection;
    transport::TransportMessage fRequestMessage;
    ::etl::array<uint8_t, 64> fRequestBuffer;
    uint32_t fClockMs;
};

TEST_F(HmacSecurityAccessTest, seed_key_round_trip_authenticates_tester)
{
    provisionKey();
    ASSERT_TRUE(fSecurity.setLevelKey(0x01U, KEY_ID));

    ::etl::array<uint8_t, 8> const seed = requestSeedAndGet();
    EXPECT_EQ(0x01U, fRequestBuffer[0U]);

    ::etl::array<uint8_t, 4> const key = expectedKey(seed);
    EXPECT_EQ(DiagReturnCode::OK, sendKey(key));
    EXPECT_TRUE(fSecurity.isAuthenticated(TESTER_ADDRESS));
    EXPECT_EQ(0x02U, fRequestBuffer[0U]);

    // A seed can only be used for a single key attempt.
    EXPECT_EQ(DiagReturnCode::ISO_REQUEST_SEQUENCE_ERROR, sendKey(key));
}

TEST_F(HmacSecurityAccessTest, wrong_key_is_rejected)
{
    provisionKey();
    ASSERT_TRUE(fSecurity.setLevelKey(0x01U, KEY_ID));

    ::etl::array<uint8_t, 8> const seed = requestSeedAndGet();
    ::etl::array<uint8_t, 4> key       = expectedKey(seed);
    key[0U] ^= 0xFFU;

    EXPECT_EQ(DiagReturnCode::ISO_INVALID_KEY, sendKey(key));
    EXPECT_FALSE(fSecurity.isAuthenticated(TESTER_ADDRESS));
}

TEST_F(HmacSecurityAccessTest, key_without_seed_is_rejected)
{
    provisionKey();
    ASSERT_TRUE(fSecurity.setLevelKey(0x01U, KEY_ID));

    ::etl::array<uint8_t, 4> const key = {0U, 0U, 0U, 0U};
    EXPECT_EQ(DiagReturnCode::ISO_REQUEST_SEQUENCE_ERROR, sendKey(key));
}

TEST_F(HmacSecurityAccessTest, lockout_after_max_attempts_and_recovery_after_delay)
{
    provisionKey();
    ASSERT_TRUE(fSecurity.setLevelKey(0x01U, KEY_ID));
    fSecurity.setMaxAttempts(3U);
    fSecurity.setLockoutDelay(1000U);

    for (uint8_t attempt = 0U; attempt < 2U; ++attempt)
    {
        ::etl::array<uint8_t, 8> const seed = requestSeedAndGet();
        ::etl::array<uint8_t, 4> key       = expectedKey(seed);
        key[1U] ^= 0xFFU;
        EXPECT_EQ(DiagReturnCode::ISO_INVALID_KEY, sendKey(key));
    }

    {
        ::etl::array<uint8_t, 8> const seed = requestSeedAndGet();
        ::etl::array<uint8_t, 4> key       = expectedKey(seed);
        key[1U] ^= 0xFFU;
        EXPECT_EQ(DiagReturnCode::ISO_EXCEEDED_NUMS_OF_ATTEMPTS, sendKey(key));
    }

    uint8_t const seedRequest[] = {0x01U};
    EXPECT_EQ(
        DiagReturnCode::ISO_REQUIRED_TIME_DELAY_NOT_EXPIRED,
        fSecurity.process(fConnection, seedRequest, static_cast<uint16_t>(sizeof(seedRequest))));

    fClockMs = 1000U;
    ::etl::array<uint8_t, 8> const seed = requestSeedAndGet();
    EXPECT_EQ(DiagReturnCode::OK, sendKey(expectedKey(seed)));
    EXPECT_TRUE(fSecurity.isAuthenticated(TESTER_ADDRESS));
}

TEST_F(HmacSecurityAccessTest, new_seed_invalidates_previous_key)
{
    provisionKey();
    ASSERT_TRUE(fSecurity.setLevelKey(0x01U, KEY_ID));

    ::etl::array<uint8_t, 8> const firstSeed  = requestSeedAndGet();
    ::etl::array<uint8_t, 4> const firstKey   = expectedKey(firstSeed);
    ::etl::array<uint8_t, 8> const secondSeed = requestSeedAndGet();

    EXPECT_NE(firstSeed, secondSeed);
    EXPECT_EQ(DiagReturnCode::ISO_INVALID_KEY, sendKey(firstKey));
}

TEST_F(HmacSecurityAccessTest, ecu_id_is_part_of_mac_when_enabled)
{
    provisionKey();
    ASSERT_TRUE(fSecurity.setLevelKey(0x01U, KEY_ID));
    fSecurity.setIncludeEcuIdInMac(true);

    ::etl::array<uint8_t, 8> seed = requestSeedAndGet();
    EXPECT_EQ(DiagReturnCode::ISO_INVALID_KEY, sendKey(expectedKey(seed)));

    seed = requestSeedAndGet();
    EXPECT_EQ(DiagReturnCode::OK, sendKey(expectedKey(seed, true, TESTER_ADDRESS)));
    EXPECT_TRUE(fSecurity.isAuthenticated(TESTER_ADDRESS));
}

TEST_F(HmacSecurityAccessTest, unsupported_subfunctions_are_rejected)
{
    uint8_t const zeroSubFunction[] = {0x00U};
    EXPECT_EQ(
        DiagReturnCode::ISO_SUBFUNCTION_NOT_SUPPORTED,
        fSecurity.process(
            fConnection, zeroSubFunction, static_cast<uint16_t>(sizeof(zeroSubFunction))));

    uint8_t const highLevel[] = {0x11U};
    EXPECT_EQ(
        DiagReturnCode::ISO_SUBFUNCTION_NOT_SUPPORTED,
        fSecurity.process(fConnection, highLevel, static_cast<uint16_t>(sizeof(highLevel))));
}

TEST_F(HmacSecurityAccessTest, missing_key_returns_conditions_not_correct)
{
    ASSERT_TRUE(fSecurity.setLevelKey(0x01U, KEY_ID));

    ::etl::array<uint8_t, 8> const seed = requestSeedAndGet();
    EXPECT_EQ(DiagReturnCode::ISO_CONDITIONS_NOT_CORRECT, sendKey(expectedKey(seed)));
}

TEST_F(HmacSecurityAccessTest, execute_routes_seed_request)
{
    provisionKey();
    ASSERT_TRUE(fSecurity.setLevelKey(0x01U, KEY_ID));

    StrictMock<DiagSessionManagerMock> sessionManager;
    fSecurity.setDefaultDiagSessionManager(sessionManager);

    uint8_t const request[] = {0x27U, 0x01U};
    transport::test::TransportMessageWithBuffer requestMessage(0xF1U, 0x10U, request, 64U);
    fConnection.requestMessage = requestMessage.get();

    EXPECT_CALL(sessionManager, getActiveSession())
        .WillRepeatedly(ReturnRef(DiagSession::APPLICATION_DEFAULT_SESSION()));
    EXPECT_CALL(sessionManager, acceptedJob(_, _, _, _))
        .WillRepeatedly(Return(DiagReturnCode::OK));

    EXPECT_EQ(
        DiagReturnCode::OK,
        fSecurity.execute(fConnection, request, static_cast<uint16_t>(sizeof(request))));

    // The service id is added as identifier at [0], the seed response follows.
    EXPECT_EQ(0x01U, requestMessage->getPayload()[1U]);
}

} // namespace
