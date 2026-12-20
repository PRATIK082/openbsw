/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include "someip/ServiceDiscovery.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <string>

namespace
{

someip::SdEntry makeEntry(
    someip::SdEntryType const type, std::uint16_t const serviceId, std::uint16_t const instanceId)
{
    someip::SdEntry entry;
    entry.type         = type;
    entry.serviceId    = serviceId;
    entry.instanceId   = instanceId;
    entry.majorVersion = 0x01U;
    entry.minorVersion = 0x00020003U;
    entry.ttl          = 0xFFFFFFU;
    return entry;
}

std::string textOf(etl::string_view const view) { return std::string(view.data(), view.size()); }

} // namespace

TEST(SomeIpSdTest, MessageRoundTrip)
{
    someip::SdMessage message;
    message.setReboot(true);
    message.setUnicast(true);

    ASSERT_EQ(
        message.addEntry(makeEntry(someip::SdEntryType::OfferService, 0x1234U, 0x0001U)),
        someip::Status::Ok);
    ASSERT_EQ(
        message.addEntry(makeEntry(someip::SdEntryType::FindService, 0x1234U, 0x0002U)),
        someip::Status::Ok);

    someip::Ipv4Endpoint endpoint;
    endpoint.address                               = {192U, 168U, 1U, 10U};
    endpoint.l4Protocol                            = someip::L4_PROTOCOL_UDP;
    endpoint.port                                  = 30501U;
    etl::array<someip::SdOption, 2> const options1 = {
        someip::SdOption::fromIpv4Endpoint(endpoint),
        someip::SdOption::fromConfiguration(etl::string_view("cfg")),
    };
    ASSERT_EQ(
        message.addEntryWithOptions(
            makeEntry(someip::SdEntryType::SubscribeEventgroup, 0x1234U, 0x0003U),
            etl::span<someip::SdOption const>(options1.data(), options1.size())),
        someip::Status::Ok);

    std::uint8_t buffer[256] = {};
    std::size_t written      = 0U;
    ASSERT_EQ(message.encode(buffer, sizeof(buffer), written), someip::Status::Ok);
    EXPECT_EQ(written, message.encodedSize());

    someip::SdMessage decoded;
    ASSERT_EQ(decoded.decode(buffer, written), someip::Status::Ok);
    EXPECT_TRUE(decoded.isReboot());
    EXPECT_TRUE(decoded.isUnicast());

    ASSERT_EQ(decoded.entries().size(), 3U);
    EXPECT_EQ(decoded.entries()[0].type, someip::SdEntryType::OfferService);
    EXPECT_EQ(decoded.entries()[0].serviceId, 0x1234U);
    EXPECT_EQ(decoded.entries()[0].instanceId, 0x0001U);
    EXPECT_EQ(decoded.entries()[0].ttl, 0xFFFFFFU);
    EXPECT_EQ(decoded.entries()[0].minorVersion, 0x00020003U);
    EXPECT_EQ(decoded.entries()[1].type, someip::SdEntryType::FindService);
    EXPECT_EQ(decoded.entries()[2].type, someip::SdEntryType::SubscribeEventgroup);
    EXPECT_EQ(decoded.entries()[2].index1, 0U);
    EXPECT_EQ(decoded.entries()[2].options1, 2U);

    ASSERT_EQ(decoded.options().size(), 2U);
    EXPECT_EQ(decoded.options()[0].type(), someip::SdOptionType::Ipv4Endpoint);
    EXPECT_EQ(decoded.options()[0].ipv4Endpoint(), endpoint);
    EXPECT_EQ(decoded.options()[1].type(), someip::SdOptionType::Configuration);
    EXPECT_EQ(textOf(decoded.options()[1].configuration()), "cfg");
}

TEST(SomeIpSdTest, Ipv6EndpointRoundTrip)
{
    someip::Ipv6Endpoint endpoint;
    endpoint.address = {0x20U, 0x01U, 0x0DU, 0xB8U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 1U};
    endpoint.l4Protocol = someip::L4_PROTOCOL_TCP;
    endpoint.port       = 443U;

    someip::SdMessage message;
    ASSERT_EQ(message.addOption(someip::SdOption::fromIpv6Endpoint(endpoint)), someip::Status::Ok);

    std::uint8_t buffer[64] = {};
    std::size_t written     = 0U;
    ASSERT_EQ(message.encode(buffer, sizeof(buffer), written), someip::Status::Ok);
    EXPECT_EQ(written, 12U + 24U);

    someip::SdMessage decoded;
    ASSERT_EQ(decoded.decode(buffer, written), someip::Status::Ok);
    ASSERT_EQ(decoded.options().size(), 1U);
    EXPECT_EQ(decoded.options()[0].type(), someip::SdOptionType::Ipv6Endpoint);
    EXPECT_EQ(decoded.options()[0].ipv6Endpoint(), endpoint);
    EXPECT_EQ(decoded.options()[0].encodedSize(), 24U);
}

TEST(SomeIpSdTest, ConfigurationOptionIsPaddedToWordBoundary)
{
    someip::SdMessage message;
    ASSERT_EQ(
        message.addOption(someip::SdOption::fromConfiguration(etl::string_view("abc"))),
        someip::Status::Ok);

    std::uint8_t buffer[64] = {};
    std::size_t written     = 0U;
    ASSERT_EQ(message.encode(buffer, sizeof(buffer), written), someip::Status::Ok);
    // 4 header + 4 entries length + 4 options length + (3 + 1 + 3) padded to 8
    EXPECT_EQ(written, 20U);
    EXPECT_EQ(buffer[11], 0x08U); // options length field counts 8 bytes
    EXPECT_EQ(buffer[19], 0x00U); // padding byte

    someip::SdMessage decoded;
    ASSERT_EQ(decoded.decode(buffer, written), someip::Status::Ok);
    ASSERT_EQ(decoded.options().size(), 1U);
    EXPECT_EQ(textOf(decoded.options()[0].configuration()), "abc");
}

TEST(SomeIpSdTest, EmptyMessageRoundTrip)
{
    someip::SdMessage message;
    std::uint8_t buffer[16] = {};
    std::size_t written     = 0U;

    ASSERT_EQ(message.encode(buffer, sizeof(buffer), written), someip::Status::Ok);
    EXPECT_EQ(written, 12U);
    EXPECT_EQ(buffer[0], 0x00U);

    someip::SdMessage decoded;
    ASSERT_EQ(decoded.decode(buffer, written), someip::Status::Ok);
    EXPECT_TRUE(decoded.entries().empty());
    EXPECT_TRUE(decoded.options().empty());
}

TEST(SomeIpSdTest, EncodeRejectsTooSmallBuffer)
{
    someip::SdMessage message;
    ASSERT_EQ(
        message.addEntry(makeEntry(someip::SdEntryType::OfferService, 1U, 2U)), someip::Status::Ok);

    std::uint8_t buffer[27] = {};
    std::size_t written     = 0U;
    EXPECT_EQ(message.encode(buffer, sizeof(buffer), written), someip::Status::BufferTooSmall);
    EXPECT_EQ(written, 0U);
}

TEST(SomeIpSdTest, EncodeRejectsInvalidEntryData)
{
    someip::SdMessage message;
    someip::SdEntry entry = makeEntry(someip::SdEntryType::OfferService, 1U, 2U);
    entry.ttl             = 0x1000000U;
    ASSERT_EQ(message.addEntry(entry), someip::Status::Ok);

    std::uint8_t buffer[64] = {};
    std::size_t written     = 0U;
    EXPECT_EQ(message.encode(buffer, sizeof(buffer), written), someip::Status::InvalidEntry);
}

TEST(SomeIpSdTest, EncodeRejectsOptionRunOutOfRange)
{
    someip::SdMessage message;
    someip::SdEntry entry = makeEntry(someip::SdEntryType::OfferService, 1U, 2U);
    entry.index1          = 1U;
    entry.options1        = 1U;
    ASSERT_EQ(message.addEntry(entry), someip::Status::Ok);

    std::uint8_t buffer[64] = {};
    std::size_t written     = 0U;
    EXPECT_EQ(message.encode(buffer, sizeof(buffer), written), someip::Status::InvalidIndex);
}

TEST(SomeIpSdTest, CapacityIsBounded)
{
    someip::SdMessage message;
    for (std::size_t i = 0U; i < someip::SdMessage::MAX_ENTRIES; ++i)
    {
        ASSERT_EQ(
            message.addEntry(makeEntry(someip::SdEntryType::OfferService, 1U, 2U)),
            someip::Status::Ok);
        ASSERT_EQ(
            message.addOption(someip::SdOption::fromConfiguration(etl::string_view("x"))),
            someip::Status::Ok);
    }
    EXPECT_EQ(
        message.addEntry(makeEntry(someip::SdEntryType::OfferService, 1U, 2U)),
        someip::Status::CapacityExceeded);
    EXPECT_EQ(
        message.addOption(someip::SdOption::fromConfiguration(etl::string_view("x"))),
        someip::Status::CapacityExceeded);
}

TEST(SomeIpSdTest, DecodeRejectsTruncatedHeader)
{
    std::uint8_t buffer[11] = {};
    someip::SdMessage message;
    EXPECT_EQ(message.decode(buffer, sizeof(buffer)), someip::Status::BufferTooSmall);
}

TEST(SomeIpSdTest, DecodeRejectsUnalignedEntriesLength)
{
    std::uint8_t buffer[16] = {};
    buffer[7]               = 15U; // entries length, not a multiple of 16
    someip::SdMessage message;
    EXPECT_EQ(message.decode(buffer, sizeof(buffer)), someip::Status::InvalidEntry);
}

TEST(SomeIpSdTest, DecodeRejectsEntriesLengthBeyondBuffer)
{
    std::uint8_t buffer[16] = {};
    buffer[7]               = 32U;
    someip::SdMessage message;
    EXPECT_EQ(message.decode(buffer, sizeof(buffer)), someip::Status::LengthMismatch);
}

TEST(SomeIpSdTest, DecodeRejectsOptionsLengthMismatch)
{
    std::uint8_t buffer[13] = {};
    buffer[11]              = 4U;
    someip::SdMessage message;
    EXPECT_EQ(message.decode(buffer, sizeof(buffer)), someip::Status::LengthMismatch);
}

TEST(SomeIpSdTest, DecodeRejectsUnknownEntryType)
{
    someip::SdMessage message;
    ASSERT_EQ(
        message.addEntry(makeEntry(someip::SdEntryType::OfferService, 1U, 2U)), someip::Status::Ok);
    std::uint8_t buffer[64] = {};
    std::size_t written     = 0U;
    ASSERT_EQ(message.encode(buffer, sizeof(buffer), written), someip::Status::Ok);
    buffer[8] = 0x42U;

    someip::SdMessage decoded;
    EXPECT_EQ(decoded.decode(buffer, written), someip::Status::InvalidEntry);
}

TEST(SomeIpSdTest, DecodeRejectsUnknownOptionType)
{
    someip::SdMessage message;
    ASSERT_EQ(
        message.addOption(someip::SdOption::fromConfiguration(etl::string_view("x"))),
        someip::Status::Ok);
    std::uint8_t buffer[64] = {};
    std::size_t written     = 0U;
    ASSERT_EQ(message.encode(buffer, sizeof(buffer), written), someip::Status::Ok);
    buffer[12] = 0x42U;

    someip::SdMessage decoded;
    EXPECT_EQ(decoded.decode(buffer, written), someip::Status::InvalidOption);
}

TEST(SomeIpSdTest, DecodeRejectsInvalidIpv4OptionLength)
{
    someip::Ipv4Endpoint endpoint;
    endpoint.address = {10U, 0U, 0U, 1U};
    endpoint.port    = 1234U;
    someip::SdMessage message;
    ASSERT_EQ(message.addOption(someip::SdOption::fromIpv4Endpoint(endpoint)), someip::Status::Ok);
    std::uint8_t buffer[64] = {};
    std::size_t written     = 0U;
    ASSERT_EQ(message.encode(buffer, sizeof(buffer), written), someip::Status::Ok);
    buffer[14] = 8U; // option length must be 9

    someip::SdMessage decoded;
    EXPECT_EQ(decoded.decode(buffer, written), someip::Status::InvalidOption);
}

TEST(SomeIpSdTest, DecodeRejectsTruncatedOption)
{
    std::uint8_t buffer[16] = {};
    buffer[11]              = 4U; // options length
    buffer[12]              = static_cast<std::uint8_t>(someip::SdOptionType::Configuration);
    buffer[14]              = 100U; // option length

    someip::SdMessage message;
    EXPECT_EQ(message.decode(buffer, sizeof(buffer)), someip::Status::InvalidOption);
}

TEST(SomeIpSdTest, DecodeRejectsOversizedConfiguration)
{
    constexpr std::size_t textLength      = someip::SdOption::MAX_CONFIGURATION_LENGTH + 1U;
    constexpr std::size_t payloadSize     = 1U + textLength;
    constexpr std::size_t rawSize         = 3U + payloadSize;
    constexpr std::size_t paddedSize      = rawSize + ((4U - (rawSize % 4U)) % 4U);
    std::uint8_t buffer[12U + paddedSize] = {};

    buffer[11] = static_cast<std::uint8_t>(paddedSize);
    buffer[12] = static_cast<std::uint8_t>(someip::SdOptionType::Configuration);
    buffer[13] = static_cast<std::uint8_t>(payloadSize >> 8U);
    buffer[14] = static_cast<std::uint8_t>(payloadSize & 0xFFU);
    for (std::size_t i = 0U; i < textLength; ++i)
    {
        buffer[16U + i] = 'a';
    }

    someip::SdMessage message;
    EXPECT_EQ(message.decode(buffer, sizeof(buffer)), someip::Status::InvalidOption);
}

TEST(SomeIpSdTest, DecodeRejectsOptionRunOutOfRange)
{
    someip::SdMessage message;
    ASSERT_EQ(
        message.addEntry(makeEntry(someip::SdEntryType::OfferService, 1U, 2U)), someip::Status::Ok);
    std::uint8_t buffer[64] = {};
    std::size_t written     = 0U;
    ASSERT_EQ(message.encode(buffer, sizeof(buffer), written), someip::Status::Ok);
    buffer[9]  = 1U;    // index of the first option run
    buffer[11] = 0x10U; // one option in the first run

    someip::SdMessage decoded;
    EXPECT_EQ(decoded.decode(buffer, written), someip::Status::InvalidIndex);
}

TEST(SomeIpSdTest, EncodeRejectsTooManyOptionsInRun)
{
    someip::SdMessage message;
    for (std::size_t i = 0U; i < someip::SdMessage::MAX_OPTIONS; ++i)
    {
        ASSERT_EQ(
            message.addOption(someip::SdOption::fromConfiguration(etl::string_view("x"))),
            someip::Status::Ok);
    }

    someip::SdEntry entry = makeEntry(someip::SdEntryType::OfferService, 1U, 2U);
    entry.index1          = 0U;
    entry.options1        = 16U; // does not fit the 4 bit option count field
    ASSERT_EQ(message.addEntry(entry), someip::Status::Ok);

    std::uint8_t buffer[256] = {};
    std::size_t written      = 0U;
    EXPECT_EQ(message.encode(buffer, sizeof(buffer), written), someip::Status::InvalidEntry);
}

TEST(SomeIpSdTest, AddEntryWithOptionsFillsIndexFields)
{
    someip::SdMessage message;
    etl::array<someip::SdOption, 1> const options1
        = {someip::SdOption::fromConfiguration(etl::string_view("a"))};
    etl::array<someip::SdOption, 1> const options2
        = {someip::SdOption::fromIpv4Endpoint(someip::Ipv4Endpoint{})};

    ASSERT_EQ(
        message.addEntryWithOptions(
            makeEntry(someip::SdEntryType::OfferService, 1U, 2U),
            etl::span<someip::SdOption const>(options1.data(), options1.size()),
            etl::span<someip::SdOption const>(options2.data(), options2.size())),
        someip::Status::Ok);

    ASSERT_EQ(message.entries().size(), 1U);
    EXPECT_EQ(message.entries()[0].index1, 0U);
    EXPECT_EQ(message.entries()[0].options1, 1U);
    EXPECT_EQ(message.entries()[0].index2, 1U);
    EXPECT_EQ(message.entries()[0].options2, 1U);
    EXPECT_EQ(message.options().size(), 2U);
}
