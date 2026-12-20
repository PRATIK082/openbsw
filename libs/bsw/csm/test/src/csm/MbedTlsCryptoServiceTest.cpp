/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include "csm/MbedTlsCryptoService.h"

#include <gtest/gtest.h>

#include <cstdint>

namespace
{
using namespace ::csm;

class MbedTlsCryptoServiceTest : public ::testing::Test
{
public:
    MbedTlsCryptoServiceTest() : fService(MbedTlsCryptoService::instance()) {}

protected:
    MbedTlsCryptoService& fService;
};

TEST_F(MbedTlsCryptoServiceTest, aes128_ecb_nist_vector)
{
    // NIST SP 800-38A, F.1.1 ECB-AES128.Encrypt, first block.
    uint8_t const key[16]
        = {0x2bU, 0x7eU, 0x15U, 0x16U, 0x28U, 0xaeU, 0xd2U, 0xa6U,
           0xabU, 0xf7U, 0x15U, 0x88U, 0x09U, 0xcfU, 0x4fU, 0x3cU};
    uint8_t const plaintext[16]
        = {0x6bU, 0xc1U, 0xbeU, 0xe2U, 0x2eU, 0x40U, 0x9fU, 0x96U,
           0xe9U, 0x3dU, 0x7eU, 0x11U, 0x73U, 0x93U, 0x17U, 0x2aU};
    uint8_t const expected[16]
        = {0x3aU, 0xd7U, 0x7bU, 0xb4U, 0x0dU, 0x7aU, 0x36U, 0x60U,
           0xa8U, 0x9eU, 0xcaU, 0xf3U, 0x24U, 0x66U, 0xefU, 0x97U};

    KeyHandle const handle = fService.importKey(KeyType::Aes128, key, sizeof(key));
    ASSERT_NE(0U, handle.id);

    uint8_t ciphertext[16];
    ASSERT_TRUE(fService.aes128EcbEncrypt(handle, plaintext, sizeof(plaintext), ciphertext));
    for (size_t i = 0U; i < sizeof(expected); ++i)
    {
        EXPECT_EQ(expected[i], ciphertext[i]);
    }

    uint8_t decrypted[16];
    ASSERT_TRUE(fService.aes128EcbDecrypt(handle, ciphertext, sizeof(ciphertext), decrypted));
    for (size_t i = 0U; i < sizeof(plaintext); ++i)
    {
        EXPECT_EQ(plaintext[i], decrypted[i]);
    }

    EXPECT_TRUE(fService.destroyKey(handle));
}

TEST_F(MbedTlsCryptoServiceTest, sha256_matches_known_vector)
{
    uint8_t const data[] = {'a', 'b', 'c'};
    uint8_t const expected[32]
        = {0xbaU, 0x78U, 0x16U, 0xbfU, 0x8fU, 0x01U, 0xcfU, 0xeaU,
           0x41U, 0x41U, 0x40U, 0xdeU, 0x5dU, 0xaeU, 0x22U, 0x23U,
           0xb0U, 0x03U, 0x61U, 0xa3U, 0x96U, 0x17U, 0x7aU, 0x9cU,
           0xb4U, 0x10U, 0xffU, 0x61U, 0xf2U, 0x00U, 0x15U, 0xadU};

    uint8_t digest[32];
    ASSERT_TRUE(fService.sha256(data, sizeof(data), digest));
    for (size_t i = 0U; i < sizeof(expected); ++i)
    {
        EXPECT_EQ(expected[i], digest[i]);
    }
}

TEST_F(MbedTlsCryptoServiceTest, hmac_sha256_and_verify)
{
    // RFC 4231, test case 2.
    uint8_t const key[]  = {'J', 'e', 'f', 'e'};
    char const message[] = "what do ya want for nothing?";
    uint8_t const expected[32]
        = {0x5bU, 0xdcU, 0xc1U, 0x46U, 0xbfU, 0x60U, 0x75U, 0x4eU,
           0x6aU, 0x04U, 0x24U, 0x26U, 0x08U, 0x95U, 0x75U, 0xc7U,
           0x5aU, 0x00U, 0x3fU, 0x08U, 0x9dU, 0x27U, 0x39U, 0x83U,
           0x9dU, 0xecU, 0x58U, 0xb9U, 0x64U, 0xecU, 0x38U, 0x43U};

    KeyHandle const handle = fService.importKey(KeyType::HmacSha256, key, sizeof(key));
    ASSERT_NE(0U, handle.id);

    uint8_t mac[32];
    ASSERT_TRUE(fService.hmacSha256(
        handle, reinterpret_cast<uint8_t const*>(message), sizeof(message) - 1U, mac));
    for (size_t i = 0U; i < sizeof(expected); ++i)
    {
        EXPECT_EQ(expected[i], mac[i]);
    }

    EXPECT_TRUE(fService.macVerify(
        handle, reinterpret_cast<uint8_t const*>(message), sizeof(message) - 1U, expected,
        sizeof(expected)));

    uint8_t tampered[32];
    for (size_t i = 0U; i < sizeof(expected); ++i)
    {
        tampered[i] = expected[i];
    }
    tampered[5] ^= 0x01U;
    EXPECT_FALSE(fService.macVerify(
        handle, reinterpret_cast<uint8_t const*>(message), sizeof(message) - 1U, tampered,
        sizeof(tampered)));

    EXPECT_TRUE(fService.destroyKey(handle));
}

TEST_F(MbedTlsCryptoServiceTest, rejects_invalid_arguments)
{
    KeyHandle const invalid{0xFFFFU};
    uint8_t buffer[16] = {};
    EXPECT_FALSE(fService.aes128EcbEncrypt(invalid, buffer, sizeof(buffer), buffer));
    EXPECT_FALSE(fService.destroyKey(invalid));
    EXPECT_FALSE(fService.sha256(nullptr, 0U, buffer));

    KeyHandle const handle = fService.importKey(KeyType::Aes128, nullptr, 0U);
    EXPECT_EQ(0U, handle.id);
}

} // namespace
