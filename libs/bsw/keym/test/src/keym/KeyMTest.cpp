/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include "csm/Csm.h"
#include "keym/KeyM.h"
#include "keym/PersistenceKeyStorage.h"
#include "persistence/Persistence.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <map>
#include <vector>

namespace
{
using namespace ::keym;

class InMemoryKeyStorage : public IKeyStorage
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
        if (failWrites)
        {
            return false;
        }
        _records[id] = std::vector<uint8_t>(data, data + length);
        return true;
    }

    bool erase(uint16_t id) override
    {
        if (failErase)
        {
            return false;
        }
        return _records.erase(id) > 0U;
    }

    std::map<uint16_t, std::vector<uint8_t>>& records() { return _records; }

    bool failWrites{false};
    bool failErase{false};

private:
    std::map<uint16_t, std::vector<uint8_t>> _records;
};

class KeyMTest : public ::testing::Test
{
public:
    KeyMTest() : fStorage(), fCrypto(::csm::SoftwareCryptoService::instance()), fKeyM()
    {
        fKeyM.init(fStorage, fCrypto);
    }

protected:
    static constexpr uint8_t AES_KEY[16]
        = {0x00U, 0x11U, 0x22U, 0x33U, 0x44U, 0x55U, 0x66U, 0x77U,
           0x88U, 0x99U, 0xAAU, 0xBBU, 0xCCU, 0xDDU, 0xEEU, 0xFFU};

    InMemoryKeyStorage fStorage;
    ::csm::SoftwareCryptoService& fCrypto;
    KeyM fKeyM;
};

TEST_F(KeyMTest, provision_and_load_imports_key)
{
    ASSERT_EQ(Result::Ok, fKeyM.provision(1U, ::csm::KeyType::Aes128, AES_KEY, sizeof(AES_KEY)));

    KeyInfo info;
    ASSERT_EQ(Result::Ok, fKeyM.getInfo(1U, info));
    EXPECT_EQ(KeyState::Provisioned, info.state);
    EXPECT_EQ(::csm::KeyType::Aes128, info.type);
    EXPECT_EQ(1U, info.version);
    EXPECT_EQ(sizeof(AES_KEY), info.length);

    ::csm::KeyHandle handle;
    ASSERT_EQ(Result::Ok, fKeyM.load(1U, handle));
    EXPECT_NE(0U, handle.id);

    uint8_t const plaintext[16]
        = {0x01U, 0x02U, 0x03U, 0x04U, 0x05U, 0x06U, 0x07U, 0x08U,
           0x09U, 0x0AU, 0x0BU, 0x0CU, 0x0DU, 0x0EU, 0x0FU, 0x10U};
    uint8_t ciphertext[16];
    uint8_t decrypted[16];
    ASSERT_TRUE(fCrypto.aes128EcbEncrypt(handle, plaintext, sizeof(plaintext), ciphertext));
    ASSERT_TRUE(fCrypto.aes128EcbDecrypt(handle, ciphertext, sizeof(ciphertext), decrypted));
    for (size_t i = 0U; i < sizeof(plaintext); ++i)
    {
        EXPECT_EQ(plaintext[i], decrypted[i]);
    }

    EXPECT_EQ(Result::Ok, fKeyM.release(handle));
}

TEST_F(KeyMTest, provision_rejects_duplicate)
{
    ASSERT_EQ(Result::Ok, fKeyM.provision(1U, ::csm::KeyType::Aes128, AES_KEY, sizeof(AES_KEY)));
    EXPECT_EQ(
        Result::AlreadyExists,
        fKeyM.provision(1U, ::csm::KeyType::Aes128, AES_KEY, sizeof(AES_KEY)));
}

TEST_F(KeyMTest, provision_rejects_invalid_arguments)
{
    EXPECT_EQ(
        Result::InvalidArgument, fKeyM.provision(0U, ::csm::KeyType::Aes128, AES_KEY, sizeof(AES_KEY)));
    EXPECT_EQ(Result::InvalidArgument, fKeyM.provision(1U, ::csm::KeyType::Aes128, nullptr, 16U));
    EXPECT_EQ(Result::InvalidArgument, fKeyM.provision(1U, ::csm::KeyType::Aes128, AES_KEY, 0U));
}

TEST_F(KeyMTest, update_rotates_key_and_increments_version)
{
    ASSERT_EQ(Result::Ok, fKeyM.provision(1U, ::csm::KeyType::Aes128, AES_KEY, sizeof(AES_KEY)));

    uint8_t const newKey[16]
        = {0xFFU, 0xEEU, 0xDDU, 0xCCU, 0xBBU, 0xAAU, 0x99U, 0x88U,
           0x77U, 0x66U, 0x55U, 0x44U, 0x33U, 0x22U, 0x11U, 0x00U};

    ::csm::KeyHandle oldHandle;
    ASSERT_EQ(Result::Ok, fKeyM.load(1U, oldHandle));

    ASSERT_EQ(Result::Ok, fKeyM.update(1U, newKey, sizeof(newKey)));

    KeyInfo info;
    ASSERT_EQ(Result::Ok, fKeyM.getInfo(1U, info));
    EXPECT_EQ(2U, info.version);

    ::csm::KeyHandle newHandle;
    ASSERT_EQ(Result::Ok, fKeyM.load(1U, newHandle));
    EXPECT_NE(oldHandle.id, newHandle.id);

    uint8_t const plaintext[16] = {0U};
    uint8_t ciphertext[16];
    uint8_t decrypted[16];
    ASSERT_TRUE(fCrypto.aes128EcbEncrypt(newHandle, plaintext, sizeof(plaintext), ciphertext));
    ASSERT_TRUE(fCrypto.aes128EcbDecrypt(newHandle, ciphertext, sizeof(ciphertext), decrypted));
    for (size_t i = 0U; i < sizeof(plaintext); ++i)
    {
        EXPECT_EQ(plaintext[i], decrypted[i]);
    }

    EXPECT_EQ(Result::Ok, fKeyM.release(newHandle));
}

TEST_F(KeyMTest, update_rejects_unknown_key)
{
    EXPECT_EQ(Result::NotFound, fKeyM.update(9U, AES_KEY, sizeof(AES_KEY)));
}

TEST_F(KeyMTest, erase_removes_key)
{
    ASSERT_EQ(Result::Ok, fKeyM.provision(1U, ::csm::KeyType::Aes128, AES_KEY, sizeof(AES_KEY)));
    ::csm::KeyHandle handle;
    ASSERT_EQ(Result::Ok, fKeyM.load(1U, handle));

    ASSERT_EQ(Result::Ok, fKeyM.erase(1U));

    KeyInfo info;
    EXPECT_EQ(Result::NotFound, fKeyM.getInfo(1U, info));
    ::csm::KeyHandle unused;
    EXPECT_EQ(Result::NotFound, fKeyM.load(1U, unused));
}

TEST_F(KeyMTest, release_rejects_unknown_handle)
{
    ::csm::KeyHandle const handle{0xDEADU};
    EXPECT_EQ(Result::NotFound, fKeyM.release(handle));
}

TEST_F(KeyMTest, corrupted_record_is_reported_invalid)
{
    ASSERT_EQ(Result::Ok, fKeyM.provision(1U, ::csm::KeyType::Aes128, AES_KEY, sizeof(AES_KEY)));
    std::vector<uint8_t>& record = fStorage.records().at(1U);
    record.back() ^= 0xFFU; // break the CRC

    KeyInfo info;
    EXPECT_EQ(Result::StorageError, fKeyM.getInfo(1U, info));
    EXPECT_EQ(KeyState::Invalid, info.state);

    ::csm::KeyHandle handle;
    EXPECT_EQ(Result::StorageError, fKeyM.load(1U, handle));
}

TEST_F(KeyMTest, storage_write_failure_is_reported)
{
    fStorage.failWrites = true;
    EXPECT_EQ(
        Result::StorageError,
        fKeyM.provision(1U, ::csm::KeyType::Aes128, AES_KEY, sizeof(AES_KEY)));
}

TEST_F(KeyMTest, operations_require_initialization)
{
    KeyM uninitialized;
    EXPECT_EQ(
        Result::NotInitialized,
        uninitialized.provision(1U, ::csm::KeyType::Aes128, AES_KEY, sizeof(AES_KEY)));
    KeyInfo info;
    EXPECT_EQ(Result::NotInitialized, uninitialized.getInfo(1U, info));
    ::csm::KeyHandle handle;
    EXPECT_EQ(Result::NotInitialized, uninitialized.load(1U, handle));
}

TEST_F(KeyMTest, persistence_backed_storage_round_trip)
{
    persistence::Persistence& nvm = persistence::Persistence::instance();

    persistence::BlockConfig blocks[2];
    blocks[0].blockId = 100U;
    blocks[0].name    = "key_slot_0";
    blocks[0].size    = 128U;
    blocks[0].crcKind = persistence::CrcKind::Crc32;
    blocks[1].blockId = 101U;
    blocks[1].name    = "key_slot_1";
    blocks[1].size    = 128U;
    blocks[1].crcKind = persistence::CrcKind::Crc32;
    ASSERT_TRUE(nvm.init(blocks, 2U));

    PersistenceKeyStorage storage(nvm, 100U);
    KeyM keyM;
    keyM.init(storage, fCrypto);

    ASSERT_EQ(Result::Ok, keyM.provision(1U, ::csm::KeyType::Aes128, AES_KEY, sizeof(AES_KEY)));

    KeyInfo info;
    ASSERT_EQ(Result::Ok, keyM.getInfo(1U, info));
    EXPECT_EQ(KeyState::Provisioned, info.state);

    ::csm::KeyHandle handle;
    ASSERT_EQ(Result::Ok, keyM.load(1U, handle));
    EXPECT_NE(0U, handle.id);
    EXPECT_EQ(Result::Ok, keyM.release(handle));

    ASSERT_EQ(Result::Ok, keyM.erase(1U));
    EXPECT_EQ(Result::NotFound, keyM.getInfo(1U, info));
}

} // namespace
