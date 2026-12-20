/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <cstring>
#include <vector>

#include <gtest/gtest.h>

#include <secureboot/HmacSha256SignatureVerifier.h>
#include <secureboot/ImageHeader.h>

#include "TestImage.h"

namespace
{

constexpr std::size_t MAX_IMAGE_LENGTH = 1024U;

std::vector<std::uint8_t> payload() { return {0x10U, 0x20U, 0x30U, 0x40U, 0x50U}; }

class ImageHeaderTest : public ::testing::Test
{
protected:
    static constexpr std::uint8_t KEY[16]
        = {0x01U,
           0x02U,
           0x03U,
           0x04U,
           0x05U,
           0x06U,
           0x07U,
           0x08U,
           0x09U,
           0x0AU,
           0x0BU,
           0x0CU,
           0x0DU,
           0x0EU,
           0x0FU,
           0x10U};

    ImageHeaderTest()
    : _crypto(csm::SoftwareCryptoService::instance())
    , _key(_crypto.importKey(csm::KeyType::HmacSha256, KEY, sizeof(KEY)))
    {}

    std::vector<std::uint8_t>
    image(securebootTest::ImageOptions const& options = securebootTest::ImageOptions{})
    {
        return securebootTest::buildImage(payload(), _crypto, _key, options);
    }

    secureboot::HeaderResult parse(
        std::vector<std::uint8_t> const& image,
        secureboot::ImageHeader& header,
        etl::span<std::uint8_t const>& parsedPayload,
        std::size_t maxImageLength = MAX_IMAGE_LENGTH)
    {
        return secureboot::ImageHeader::parse(
            securebootTest::asSpan(image), maxImageLength, header, parsedPayload);
    }

    csm::SoftwareCryptoService& _crypto;
    csm::KeyHandle _key;
};

TEST_F(ImageHeaderTest, ParsesValidImage)
{
    std::vector<std::uint8_t> const img = image();
    secureboot::ImageHeader header;
    etl::span<std::uint8_t const> parsedPayload;
    ASSERT_EQ(parse(img, header, parsedPayload), secureboot::HeaderResult::Ok);

    EXPECT_EQ(header.magic, secureboot::ImageHeader::MAGIC);
    EXPECT_EQ(header.version, secureboot::ImageHeader::FORMAT_VERSION);
    EXPECT_EQ(header.imageLength, payload().size());
    EXPECT_EQ(header.antiRollbackCounter, 1U);
    EXPECT_EQ(header.signature.size(), secureboot::HmacSha256SignatureVerifier::MAC_LENGTH);
    ASSERT_EQ(parsedPayload.size(), payload().size());
    EXPECT_EQ(std::memcmp(parsedPayload.data(), payload().data(), payload().size()), 0);

    std::uint8_t digest[secureboot::ImageHeader::HASH_LENGTH] = {};
    ASSERT_TRUE(_crypto.sha256(payload().data(), payload().size(), digest));
    EXPECT_EQ(std::memcmp(header.imageHash.data(), digest, sizeof(digest)), 0);
}

TEST_F(ImageHeaderTest, RejectsEmptyAndTruncatedHeader)
{
    secureboot::ImageHeader header;
    etl::span<std::uint8_t const> parsedPayload;

    std::vector<std::uint8_t> const empty;
    EXPECT_EQ(parse(empty, header, parsedPayload), secureboot::HeaderResult::InvalidHeader);

    std::vector<std::uint8_t> truncated = image();
    truncated.resize(secureboot::ImageHeader::SERIALIZED_SIZE - 1U);
    EXPECT_EQ(parse(truncated, header, parsedPayload), secureboot::HeaderResult::InvalidHeader);
}

TEST_F(ImageHeaderTest, RejectsBadMagic)
{
    securebootTest::ImageOptions options;
    options.magic                       = 0x12345678U;
    std::vector<std::uint8_t> const img = image(options);

    secureboot::ImageHeader header;
    etl::span<std::uint8_t const> parsedPayload;
    EXPECT_EQ(parse(img, header, parsedPayload), secureboot::HeaderResult::InvalidHeader);
}

TEST_F(ImageHeaderTest, RejectsUnsupportedVersion)
{
    securebootTest::ImageOptions options;
    options.version = static_cast<std::uint16_t>(secureboot::ImageHeader::FORMAT_VERSION + 1U);
    std::vector<std::uint8_t> const img = image(options);

    secureboot::ImageHeader header;
    etl::span<std::uint8_t const> parsedPayload;
    EXPECT_EQ(parse(img, header, parsedPayload), secureboot::HeaderResult::InvalidHeader);
}

TEST_F(ImageHeaderTest, RejectsNonZeroReservedFields)
{
    secureboot::ImageHeader header;
    etl::span<std::uint8_t const> parsedPayload;

    securebootTest::ImageOptions options;
    options.reserved = 1U;
    EXPECT_EQ(
        parse(image(options), header, parsedPayload), secureboot::HeaderResult::InvalidHeader);

    securebootTest::ImageOptions options2;
    options2.reserved2 = 1U;
    EXPECT_EQ(
        parse(image(options2), header, parsedPayload), secureboot::HeaderResult::InvalidHeader);
}

TEST_F(ImageHeaderTest, RejectsInvalidLengthFields)
{
    secureboot::ImageHeader header;
    etl::span<std::uint8_t const> parsedPayload;

    std::vector<std::uint8_t> zeroSignature = image();
    securebootTest::writeU16(zeroSignature, 48U, 0U);
    EXPECT_EQ(parse(zeroSignature, header, parsedPayload), secureboot::HeaderResult::InvalidHeader);

    std::vector<std::uint8_t> tooLongSignature = image();
    securebootTest::writeU16(
        tooLongSignature,
        48U,
        static_cast<std::uint16_t>(secureboot::ImageHeader::MAX_SIGNATURE_LENGTH + 1U));
    EXPECT_EQ(
        parse(tooLongSignature, header, parsedPayload), secureboot::HeaderResult::InvalidHeader);

    std::vector<std::uint8_t> zeroImage = image();
    securebootTest::writeU32(zeroImage, 8U, 0U);
    EXPECT_EQ(parse(zeroImage, header, parsedPayload), secureboot::HeaderResult::InvalidHeader);
}

TEST_F(ImageHeaderTest, RejectsTrailingBytes)
{
    std::vector<std::uint8_t> img = image();
    img.push_back(0xAAU);

    secureboot::ImageHeader header;
    etl::span<std::uint8_t const> parsedPayload;
    EXPECT_EQ(parse(img, header, parsedPayload), secureboot::HeaderResult::InvalidHeader);
}

TEST_F(ImageHeaderTest, RejectsOversizedImage)
{
    secureboot::ImageHeader header;
    etl::span<std::uint8_t const> parsedPayload;

    // Payload exceeds the configured limit.
    EXPECT_EQ(
        parse(image(), header, parsedPayload, payload().size() - 1U),
        secureboot::HeaderResult::ImageTooLarge);

    // Declared length exceeds the provided buffer.
    securebootTest::ImageOptions options;
    options.declaredLength = static_cast<std::uint32_t>(payload().size() + 32U);
    EXPECT_EQ(
        parse(image(options), header, parsedPayload), secureboot::HeaderResult::ImageTooLarge);
}

} // namespace
