/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <vector>

#include <gtest/gtest.h>

#include <secureboot/HmacSha256SignatureVerifier.h>
#include <secureboot/ImageHeader.h>
#include <secureboot/InMemoryRollbackCounterStorage.h>
#include <secureboot/SecureBootVerifier.h>

#include "TestImage.h"

namespace
{

constexpr std::size_t MAX_IMAGE_LENGTH = 1024U;

std::vector<std::uint8_t> payload()
{
    return {0xDEU, 0xADU, 0xBEU, 0xEFU, 0x01U, 0x02U, 0x03U, 0x04U};
}

class SecureBootVerifierTest : public ::testing::Test
{
protected:
    static constexpr std::uint8_t KEY[16]
        = {0x10U,
           0x20U,
           0x30U,
           0x40U,
           0x50U,
           0x60U,
           0x70U,
           0x80U,
           0x90U,
           0xA0U,
           0xB0U,
           0xC0U,
           0xD0U,
           0xE0U,
           0xF0U,
           0x00U};

    SecureBootVerifierTest()
    : _crypto(csm::SoftwareCryptoService::instance())
    , _key(_crypto.importKey(csm::KeyType::HmacSha256, KEY, sizeof(KEY)))
    , _signatureVerifier(_crypto, _key)
    , _verifier(_crypto, _signatureVerifier, _storage, MAX_IMAGE_LENGTH)
    {}

    secureboot::SecureBootVerifier::Result verify(std::vector<std::uint8_t> const& image)
    {
        return _verifier.verify(securebootTest::asSpan(image));
    }

    std::vector<std::uint8_t> image(std::uint32_t counter = 1U)
    {
        securebootTest::ImageOptions options;
        options.counter = counter;
        return securebootTest::buildImage(payload(), _crypto, _key, options);
    }

    csm::SoftwareCryptoService& _crypto;
    csm::KeyHandle _key;
    secureboot::HmacSha256SignatureVerifier _signatureVerifier;
    secureboot::InMemoryRollbackCounterStorage _storage;
    secureboot::SecureBootVerifier _verifier;
};

TEST_F(SecureBootVerifierTest, AcceptsValidImageAndPersistsCounter)
{
    EXPECT_EQ(verify(image(3U)), secureboot::SecureBootVerifier::Result::Ok);
    EXPECT_EQ(_storage.value(), 3U);
}

TEST_F(SecureBootVerifierTest, AcceptsImageWithEqualCounter)
{
    ASSERT_TRUE(_storage.write(3U));
    EXPECT_EQ(verify(image(3U)), secureboot::SecureBootVerifier::Result::Ok);
    EXPECT_EQ(_storage.value(), 3U);
}

TEST_F(SecureBootVerifierTest, RejectsTamperedPayload)
{
    std::vector<std::uint8_t> img = image(3U);
    img.back()                    = static_cast<std::uint8_t>(img.back() ^ 0xFFU);

    EXPECT_EQ(verify(img), secureboot::SecureBootVerifier::Result::HashMismatch);
    EXPECT_EQ(_storage.value(), 0U);
}

TEST_F(SecureBootVerifierTest, RejectsBadSignature)
{
    std::vector<std::uint8_t> img = image(3U);
    img[secureboot::ImageHeader::SERIALIZED_SIZE]
        = static_cast<std::uint8_t>(img[secureboot::ImageHeader::SERIALIZED_SIZE] ^ 0x01U);

    EXPECT_EQ(verify(img), secureboot::SecureBootVerifier::Result::SignatureInvalid);
    EXPECT_EQ(_storage.value(), 0U);
}

TEST_F(SecureBootVerifierTest, RejectsRollback)
{
    ASSERT_TRUE(_storage.write(5U));
    EXPECT_EQ(verify(image(4U)), secureboot::SecureBootVerifier::Result::RollbackDetected);
    EXPECT_EQ(_storage.value(), 5U);
}

TEST_F(SecureBootVerifierTest, RejectsMalformedHeader)
{
    std::vector<std::uint8_t> const shortImage(4U, 0U);
    EXPECT_EQ(verify(shortImage), secureboot::SecureBootVerifier::Result::InvalidHeader);

    std::vector<std::uint8_t> truncated = image();
    truncated.resize(secureboot::ImageHeader::SERIALIZED_SIZE - 1U);
    EXPECT_EQ(verify(truncated), secureboot::SecureBootVerifier::Result::InvalidHeader);

    std::vector<std::uint8_t> badMagic = image();
    securebootTest::writeU32(badMagic, 0U, 0U);
    EXPECT_EQ(verify(badMagic), secureboot::SecureBootVerifier::Result::InvalidHeader);
}

TEST_F(SecureBootVerifierTest, RejectsOversizedImage)
{
    std::vector<std::uint8_t> const oversized(MAX_IMAGE_LENGTH + 1U, 0xAAU);
    EXPECT_EQ(
        verify(securebootTest::buildImage(oversized, _crypto, _key)),
        secureboot::SecureBootVerifier::Result::ImageTooLarge);

    securebootTest::ImageOptions options;
    options.declaredLength = static_cast<std::uint32_t>(payload().size() + 100U);
    EXPECT_EQ(
        verify(securebootTest::buildImage(payload(), _crypto, _key, options)),
        secureboot::SecureBootVerifier::Result::ImageTooLarge);
}

TEST_F(SecureBootVerifierTest, CounterOnlyRaisedAfterSuccess)
{
    ASSERT_TRUE(_storage.write(2U));

    EXPECT_EQ(verify(image(1U)), secureboot::SecureBootVerifier::Result::RollbackDetected);
    EXPECT_EQ(_storage.value(), 2U);

    EXPECT_EQ(verify(image(7U)), secureboot::SecureBootVerifier::Result::Ok);
    EXPECT_EQ(_storage.value(), 7U);

    // The previously accepted image is now a rollback.
    EXPECT_EQ(verify(image(7U)), secureboot::SecureBootVerifier::Result::Ok);
    EXPECT_EQ(verify(image(6U)), secureboot::SecureBootVerifier::Result::RollbackDetected);
    EXPECT_EQ(_storage.value(), 7U);
}

TEST(SecureBootVerifierDefaultTest, NotConfiguredWithoutDependencies)
{
    secureboot::SecureBootVerifier verifier;
    std::vector<std::uint8_t> const image(8U, 0U);
    EXPECT_EQ(
        verifier.verify(securebootTest::asSpan(image)),
        secureboot::SecureBootVerifier::Result::NotConfigured);
}

} // namespace
