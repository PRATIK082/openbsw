/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <updateverify/HmacSignatureVerifier.h>

#include <cstdint>

#include <gtest/gtest.h>

#include "TestHelpers.h"

namespace
{

using updateverify::HmacSignatureVerifier;

std::uint8_t const MESSAGE[5] = {0x01U, 0x02U, 0x03U, 0x04U, 0x05U};

class HmacSignatureVerifierTest : public ::testing::Test
{
protected:
    HmacSignatureVerifierTest()
    : _key(updateverify_test::importTestKey(_crypto)), _verifier(_crypto, _key)
    {
        (void)_crypto.hmacSha256(_key, MESSAGE, sizeof(MESSAGE), _mac);
    }

    csm::ICryptoService& _crypto = csm::SoftwareCryptoService::instance();
    csm::KeyHandle _key;
    HmacSignatureVerifier _verifier;
    std::uint8_t _mac[HmacSignatureVerifier::MAC_SIZE] = {};
};

} // namespace

TEST_F(HmacSignatureVerifierTest, AcceptsValidMac)
{
    EXPECT_TRUE(_verifier.verify(MESSAGE, sizeof(MESSAGE), _mac, sizeof(_mac)));
}

TEST_F(HmacSignatureVerifierTest, RejectsTamperedMac)
{
    _mac[0] ^= 0x01U;
    EXPECT_FALSE(_verifier.verify(MESSAGE, sizeof(MESSAGE), _mac, sizeof(_mac)));
}

TEST_F(HmacSignatureVerifierTest, RejectsTamperedData)
{
    std::uint8_t tampered[sizeof(MESSAGE)] = {};
    for (std::size_t i = 0U; i < sizeof(MESSAGE); ++i)
    {
        tampered[i] = MESSAGE[i];
    }
    tampered[2] ^= 0x80U;
    EXPECT_FALSE(_verifier.verify(tampered, sizeof(tampered), _mac, sizeof(_mac)));
}

TEST_F(HmacSignatureVerifierTest, RejectsWrongSignatureLength)
{
    EXPECT_FALSE(_verifier.verify(MESSAGE, sizeof(MESSAGE), _mac, sizeof(_mac) - 1U));
}

TEST_F(HmacSignatureVerifierTest, RejectsNullSignature)
{
    EXPECT_FALSE(_verifier.verify(MESSAGE, sizeof(MESSAGE), nullptr, sizeof(_mac)));
}
