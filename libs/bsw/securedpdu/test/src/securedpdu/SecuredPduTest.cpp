/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <csm/Csm.h>
#include <keym/KeyM.h>
#include <persistence/Persistence.h>
#include <securedpdu/FreshnessManager.h>
#include <securedpdu/PersistenceFreshnessStorage.h>
#include <securedpdu/SecuredFrameHandler.h>
#include <securedpdu/SecuredPduHandler.h>

#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <map>
#include <vector>

namespace
{
using namespace ::securedpdu;

class InMemoryKeyStorage : public ::keym::IKeyStorage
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
        (void)std::memcpy(data, it->second.data(), it->second.size());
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

class SecuredPduTest : public ::testing::Test
{
public:
    SecuredPduTest()
    : _crypto(::csm::SoftwareCryptoService::instance())
    , _freshnessStorage()
    , _freshness(_freshnessStorage)
    , _handler(_keyM, _crypto, _freshness)
    {
        _keyM.init(_keyStorage, _crypto);
    }

protected:
    static constexpr uint32_t PDU_ID = 42U;
    static constexpr uint16_t KEY_ID = 1U;

    void provisionHmacKey(uint16_t id = KEY_ID)
    {
        uint8_t key[32];
        for (size_t i = 0U; i < sizeof(key); ++i)
        {
            key[i] = static_cast<uint8_t>((i * 7U) + 3U);
        }
        ASSERT_EQ(
            ::keym::Result::Ok, _keyM.provision(id, ::csm::KeyType::HmacSha256, key, sizeof(key)));
    }

    void configurePdu(uint32_t pduId = PDU_ID,
                      uint16_t keyId = KEY_ID,
                      uint8_t authenticatorLength = 8U,
                      uint8_t replayWindow = 0U)
    {
        SecuredPduConfig config;
        config.pduId               = pduId;
        config.keyId               = keyId;
        config.authenticatorLength = authenticatorLength;
        config.replayWindow        = replayWindow;
        ASSERT_TRUE(_handler.init(&config, 1U));
    }

    static std::vector<uint8_t> makePayload(size_t length = 8U)
    {
        std::vector<uint8_t> payload(length);
        for (size_t i = 0U; i < length; ++i)
        {
            payload[i] = static_cast<uint8_t>(0xA0U + i);
        }
        return payload;
    }

    std::vector<uint8_t> tryBuild(uint32_t pduId, std::vector<uint8_t> const& payload)
    {
        std::vector<uint8_t> out(payload.size() + FRESHNESS_LENGTH + MAX_AUTHENTICATOR_LENGTH);
        uint16_t outLength = 0U;
        bool const ok = _handler.buildSecuredPdu(pduId,
                                                 payload.data(),
                                                 static_cast<uint16_t>(payload.size()),
                                                 out.data(),
                                                 static_cast<uint16_t>(out.size()),
                                                 outLength);
        if (!ok)
        {
            return {};
        }
        out.resize(outLength);
        return out;
    }

    std::vector<uint8_t> build(uint32_t pduId, std::vector<uint8_t> const& payload)
    {
        std::vector<uint8_t> out = tryBuild(pduId, payload);
        EXPECT_FALSE(out.empty());
        return out;
    }

    bool verify(uint32_t pduId, std::vector<uint8_t> const& secured, std::vector<uint8_t>& payload)
    {
        payload.assign(secured.size(), 0U);
        uint16_t payloadLength = 0U;
        bool const ok = _handler.verifySecuredPdu(pduId,
                                                  secured.data(),
                                                  static_cast<uint16_t>(secured.size()),
                                                  payload.data(),
                                                  static_cast<uint16_t>(payload.size()),
                                                  payloadLength);
        if (ok)
        {
            payload.resize(payloadLength);
        }
        return ok;
    }

    InMemoryKeyStorage _keyStorage;
    ::csm::SoftwareCryptoService& _crypto;
    ::keym::KeyM _keyM;
    InMemoryFreshnessStorage _freshnessStorage;
    FreshnessManager _freshness;
    SecuredPduHandler _handler;
};

TEST_F(SecuredPduTest, roundTripAccepted)
{
    provisionHmacKey();
    configurePdu();

    std::vector<uint8_t> const original = makePayload(12U);
    std::vector<uint8_t> const secured  = build(PDU_ID, original);

    ASSERT_EQ(original.size() + FRESHNESS_LENGTH + 8U, secured.size());
    // Freshness counter 1 is appended big endian before the MAC.
    size_t const counterOffset = original.size();
    EXPECT_EQ(0U, secured[counterOffset]);
    EXPECT_EQ(0U, secured[counterOffset + 1U]);
    EXPECT_EQ(0U, secured[counterOffset + 2U]);
    EXPECT_EQ(1U, secured[counterOffset + 3U]);

    std::vector<uint8_t> received;
    ASSERT_TRUE(verify(PDU_ID, secured, received));
    EXPECT_TRUE(original == received);
}

TEST_F(SecuredPduTest, configurableAuthenticatorLength)
{
    provisionHmacKey();
    configurePdu(PDU_ID, KEY_ID, 16U);

    std::vector<uint8_t> const original = makePayload(4U);
    std::vector<uint8_t> const secured  = build(PDU_ID, original);
    EXPECT_EQ(original.size() + FRESHNESS_LENGTH + 16U, secured.size());

    std::vector<uint8_t> received;
    EXPECT_TRUE(verify(PDU_ID, secured, received));
    EXPECT_TRUE(original == received);
}

TEST_F(SecuredPduTest, tamperedMacRejected)
{
    provisionHmacKey();
    configurePdu();

    std::vector<uint8_t> secured = build(PDU_ID, makePayload());
    secured.back() ^= 0x01U;

    std::vector<uint8_t> received;
    EXPECT_FALSE(verify(PDU_ID, secured, received));
}

TEST_F(SecuredPduTest, tamperedPayloadRejected)
{
    provisionHmacKey();
    configurePdu();

    std::vector<uint8_t> secured = build(PDU_ID, makePayload());
    secured[0] ^= 0x01U;

    std::vector<uint8_t> received;
    EXPECT_FALSE(verify(PDU_ID, secured, received));
}

TEST_F(SecuredPduTest, replayedCounterRejected)
{
    provisionHmacKey();
    configurePdu();

    std::vector<uint8_t> const secured = build(PDU_ID, makePayload());

    std::vector<uint8_t> received;
    ASSERT_TRUE(verify(PDU_ID, secured, received));
    EXPECT_FALSE(verify(PDU_ID, secured, received));
}

TEST_F(SecuredPduTest, outOfWindowCounterRejected)
{
    provisionHmacKey();
    configurePdu(PDU_ID, KEY_ID, 8U, 2U);

    std::vector<std::vector<uint8_t>> secured;
    for (size_t i = 0U; i < 10U; ++i)
    {
        secured.push_back(build(PDU_ID, makePayload(4U)));
    }

    std::vector<uint8_t> received;
    for (auto const& pdu : secured)
    {
        ASSERT_TRUE(verify(PDU_ID, pdu, received));
    }

    // Counter 5 is five behind the last accepted counter (10).
    EXPECT_FALSE(verify(PDU_ID, secured[4], received));
    // Counter 9 is one behind and inside the replay window.
    EXPECT_TRUE(verify(PDU_ID, secured[8], received));
    // A counter ahead of the window is still accepted.
    EXPECT_TRUE(verify(PDU_ID, build(PDU_ID, makePayload(4U)), received));
}

TEST_F(SecuredPduTest, keyNotFoundRejected)
{
    provisionHmacKey();
    configurePdu();
    std::vector<uint8_t> const secured = build(PDU_ID, makePayload());

    // Re-point the PDU at a key that was never provisioned.
    configurePdu(PDU_ID, 7U);

    std::vector<uint8_t> received;
    EXPECT_FALSE(verify(PDU_ID, secured, received));
    EXPECT_TRUE(tryBuild(PDU_ID, makePayload()).empty());
}

TEST_F(SecuredPduTest, freshnessPersistedAcrossHandlerInstances)
{
    provisionHmacKey();
    configurePdu();

    std::vector<uint8_t> const first = build(PDU_ID, makePayload(4U));
    std::vector<uint8_t> received;
    ASSERT_TRUE(verify(PDU_ID, first, received));

    // A second handler with its own FreshnessManager but the same storage.
    FreshnessManager secondFreshness(_freshnessStorage);
    SecuredPduHandler secondHandler(_keyM, _crypto, secondFreshness);
    SecuredPduConfig config;
    config.pduId = PDU_ID;
    config.keyId = KEY_ID;
    ASSERT_TRUE(secondHandler.init(&config, 1U));

    std::vector<uint8_t> second(first.size(), 0U);
    uint16_t secondLength = 0U;
    ASSERT_TRUE(secondHandler.buildSecuredPdu(PDU_ID,
                                              makePayload(4U).data(),
                                              4U,
                                              second.data(),
                                              static_cast<uint16_t>(second.size()),
                                              secondLength));
    // Transmit counter continues at 2 after the restart.
    ASSERT_EQ(first.size(), secondLength);
    EXPECT_EQ(2U, second[secondLength - 9U]);

    // The receive window survived as well: the first PDU is a replay now.
    uint16_t payloadLength = 0U;
    uint8_t payload[16];
    EXPECT_FALSE(secondHandler.verifySecuredPdu(PDU_ID,
                                                first.data(),
                                                static_cast<uint16_t>(first.size()),
                                                payload,
                                                sizeof(payload),
                                                payloadLength));
}

TEST_F(SecuredPduTest, truncatedAndBadLengthRejected)
{
    provisionHmacKey();
    configurePdu();

    std::vector<uint8_t> const secured = build(PDU_ID, makePayload(4U));
    std::vector<uint8_t> received;

    // Dropped MAC byte.
    std::vector<uint8_t> truncated(secured.begin(), secured.end() - 1);
    EXPECT_FALSE(verify(PDU_ID, truncated, received));

    // Shorter than freshness counter + MAC.
    std::vector<uint8_t> tooShort(secured.begin(), secured.begin() + (FRESHNESS_LENGTH + 8U - 1U));
    EXPECT_FALSE(verify(PDU_ID, tooShort, received));

    // Extra trailing byte: the MAC no longer covers the whole "payload".
    std::vector<uint8_t> extended = secured;
    extended.push_back(0x00U);
    EXPECT_FALSE(verify(PDU_ID, extended, received));
}

TEST_F(SecuredPduTest, emptyPayloadRoundTrip)
{
    provisionHmacKey();
    configurePdu();

    std::vector<uint8_t> out(FRESHNESS_LENGTH + 8U, 0U);
    uint16_t outLength = 0U;
    ASSERT_TRUE(_handler.buildSecuredPdu(
        PDU_ID, nullptr, 0U, out.data(), static_cast<uint16_t>(out.size()), outLength));
    ASSERT_EQ(FRESHNESS_LENGTH + 8U, outLength);
    out.resize(outLength);

    std::vector<uint8_t> received(1U, 0U);
    uint16_t payloadLength = 0U;
    EXPECT_TRUE(_handler.verifySecuredPdu(PDU_ID,
                                          out.data(),
                                          outLength,
                                          received.data(),
                                          static_cast<uint16_t>(received.size()),
                                          payloadLength));
    EXPECT_EQ(0U, payloadLength);
}

TEST_F(SecuredPduTest, unknownPduAndInvalidConfigRejected)
{
    provisionHmacKey();

    SecuredPduConfig config;
    config.pduId = PDU_ID;
    config.keyId = KEY_ID;

    // Handler not initialized.
    EXPECT_TRUE(tryBuild(PDU_ID, makePayload()).empty());

    // Zero authenticator length.
    config.authenticatorLength = 0U;
    EXPECT_FALSE(_handler.init(&config, 1U));

    // Authenticator longer than HMAC-SHA256.
    config.authenticatorLength = 33U;
    EXPECT_FALSE(_handler.init(&config, 1U));

    // Key id 0 is not a valid keym key.
    config.authenticatorLength = 8U;
    config.keyId               = 0U;
    EXPECT_FALSE(_handler.init(&config, 1U));

    // Duplicate PDU ids.
    config.keyId = KEY_ID;
    SecuredPduConfig const duplicate = config;
    SecuredPduConfig const configs[2] = {config, duplicate};
    EXPECT_FALSE(_handler.init(configs, 2U));

    // Valid config, but an unknown PDU id.
    ASSERT_TRUE(_handler.init(&config, 1U));
    EXPECT_TRUE(tryBuild(PDU_ID + 1U, makePayload()).empty());
    std::vector<uint8_t> received;
    EXPECT_FALSE(verify(PDU_ID + 1U, build(PDU_ID, makePayload()), received));
}

TEST_F(SecuredPduTest, frameHandlerAdapter)
{
    provisionHmacKey();
    configurePdu();

    SecuredFrameHandler frameHandler(_handler);
    std::vector<uint8_t> const original = makePayload(6U);
    std::vector<uint8_t> secured(original.size() + FRESHNESS_LENGTH + 8U, 0U);
    uint16_t securedLength = 0U;
    ASSERT_TRUE(frameHandler.onTransmit(PDU_ID,
                                        original.data(),
                                        static_cast<uint16_t>(original.size()),
                                        secured.data(),
                                        static_cast<uint16_t>(secured.size()),
                                        securedLength));
    secured.resize(securedLength);

    std::vector<uint8_t> received(original.size(), 0U);
    uint16_t payloadLength = 0U;
    ASSERT_TRUE(frameHandler.onReceive(PDU_ID,
                                       secured.data(),
                                       securedLength,
                                       received.data(),
                                       static_cast<uint16_t>(received.size()),
                                       payloadLength));
    received.resize(payloadLength);
    EXPECT_TRUE(original == received);
}

TEST(FreshnessManagerTest, transmitCounterOverflowIsRejected)
{
    InMemoryFreshnessStorage storage;
    FreshnessRecord record;
    record.transmitCounter = 0xFFFFFFFEU;
    ASSERT_TRUE(storage.write(7U, record));

    FreshnessManager manager(storage);
    ASSERT_TRUE(manager.configure(7U));

    uint32_t counter = 0U;
    ASSERT_TRUE(manager.nextTransmitCounter(7U, counter));
    EXPECT_EQ(0xFFFFFFFFU, counter);
    EXPECT_FALSE(manager.nextTransmitCounter(7U, counter));
}

TEST(FreshnessManagerTest, receiveCounterWrapAround)
{
    InMemoryFreshnessStorage storage;
    FreshnessRecord record;
    record.lastAcceptedCounter = 0xFFFFFFFEU;
    record.receiveInitialized  = true;
    ASSERT_TRUE(storage.write(7U, record));

    FreshnessManager manager(storage);
    ASSERT_TRUE(manager.configure(7U, 2U));

    // Wrap-around: counter 1 is ahead of 0xFFFFFFFE.
    EXPECT_TRUE(manager.acceptReceivedCounter(7U, 1U));
    // Two behind the new reference is still inside the window.
    EXPECT_TRUE(manager.acceptReceivedCounter(7U, 0xFFFFFFFFU));
    // Exact replay is always rejected.
    EXPECT_FALSE(manager.acceptReceivedCounter(7U, 1U));
    // Far behind the reference is outside the window.
    EXPECT_FALSE(manager.acceptReceivedCounter(7U, 0xFFFFF000U));
}

TEST(FreshnessManagerTest, storageWriteFailureIsReported)
{
    InMemoryFreshnessStorage storage;
    FreshnessManager manager(storage);
    ASSERT_TRUE(manager.configure(7U));
    ASSERT_TRUE(manager.configure(8U));

    // Leave exactly one free slot in the in-memory storage.
    for (uint32_t id = 0U; id < MAX_SECURED_PDUS - 1U; ++id)
    {
        FreshnessRecord record;
        ASSERT_TRUE(storage.write(100U + id, record));
    }

    // PDU 7 takes the last slot, PDU 8 cannot be persisted.
    uint32_t counter = 0U;
    EXPECT_TRUE(manager.nextTransmitCounter(7U, counter));
    EXPECT_FALSE(manager.nextTransmitCounter(8U, counter));
}

TEST(PersistenceFreshnessStorageTest, roundTrip)
{
    ::persistence::Persistence& nvm = ::persistence::Persistence::instance();

    ::persistence::BlockConfig blocks[1];
    blocks[0].blockId = 205U;
    blocks[0].name    = "freshness";
    blocks[0].size    = 32U;
    blocks[0].crcKind = ::persistence::CrcKind::Crc32;
    ASSERT_TRUE(nvm.init(blocks, 1U));

    PersistenceFreshnessStorage storage(nvm, 200U);

    // Never written block: no record.
    FreshnessRecord untouched;
    EXPECT_FALSE(storage.read(5U, untouched));

    FreshnessRecord record;
    record.transmitCounter     = 0x01020304U;
    record.lastAcceptedCounter = 0x05060708U;
    record.receiveInitialized  = true;
    ASSERT_TRUE(storage.write(5U, record));

    FreshnessRecord loaded;
    ASSERT_TRUE(storage.read(5U, loaded));
    EXPECT_EQ(record.transmitCounter, loaded.transmitCounter);
    EXPECT_EQ(record.lastAcceptedCounter, loaded.lastAcceptedCounter);
    EXPECT_TRUE(loaded.receiveInitialized);
}

} // namespace
