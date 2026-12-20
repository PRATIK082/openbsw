/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include "someip/Message.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>

namespace
{

someip::Header makeRequestHeader()
{
    someip::Header header;
    header.serviceId        = 0x1234U;
    header.methodId         = 0x5678U;
    header.clientId         = 0x9ABCU;
    header.sessionId        = 0xDEF0U;
    header.protocolVersion  = 0x01U;
    header.interfaceVersion = 0x02U;
    header.messageType      = someip::MessageType::Request;
    header.returnCode       = someip::ReturnCode::Ok;
    return header;
}

} // namespace

TEST(SomeIpMessageTest, AccessorsCombineIdFields)
{
    someip::Header const header = makeRequestHeader();
    EXPECT_EQ(header.messageId(), 0x12345678U);
    EXPECT_EQ(header.requestId(), 0x9ABCDEF0U);
}

TEST(SomeIpMessageTest, EncodeWritesBigEndianHeader)
{
    someip::Header const header  = makeRequestHeader();
    std::uint8_t const payload[] = {0xAAU, 0xBBU};
    std::uint8_t buffer[32]      = {};
    std::size_t written          = 0U;

    ASSERT_EQ(
        someip::encode(header, payload, sizeof(payload), buffer, sizeof(buffer), written),
        someip::Status::Ok);
    EXPECT_EQ(written, someip::MESSAGE_HEADER_SIZE + sizeof(payload));

    std::uint8_t const expected[] = {
        0x12U,
        0x34U,
        0x56U,
        0x78U, // message id
        0x00U,
        0x00U,
        0x00U,
        0x0AU, // length: 8 + 2 payload bytes
        0x9AU,
        0xBCU,
        0xDEU,
        0xF0U, // request id
        0x01U, // protocol version
        0x02U, // interface version
        0x00U, // message type: REQUEST
        0x00U, // return code: E_OK
        0xAAU,
        0xBBU, // payload
    };
    ASSERT_EQ(sizeof(expected), written);
    for (std::size_t i = 0U; i < written; ++i)
    {
        EXPECT_EQ(buffer[i], expected[i]) << "byte " << i;
    }
}

TEST(SomeIpMessageTest, DecodeRoundTripWithPayload)
{
    someip::Header const header  = makeRequestHeader();
    std::uint8_t const payload[] = {0x01U, 0x02U, 0x03U, 0x04U, 0x05U};
    std::uint8_t buffer[32]      = {};
    std::size_t written          = 0U;
    ASSERT_EQ(
        someip::encode(header, payload, sizeof(payload), buffer, sizeof(buffer), written),
        someip::Status::Ok);

    someip::Message message;
    ASSERT_EQ(someip::decode(buffer, written, message), someip::Status::Ok);
    EXPECT_EQ(message.header.serviceId, header.serviceId);
    EXPECT_EQ(message.header.methodId, header.methodId);
    EXPECT_EQ(message.header.clientId, header.clientId);
    EXPECT_EQ(message.header.sessionId, header.sessionId);
    EXPECT_EQ(message.header.protocolVersion, header.protocolVersion);
    EXPECT_EQ(message.header.interfaceVersion, header.interfaceVersion);
    EXPECT_EQ(message.header.messageType, someip::MessageType::Request);
    EXPECT_EQ(message.header.returnCode, someip::ReturnCode::Ok);
    ASSERT_EQ(message.payloadSize, sizeof(payload));
    EXPECT_EQ(message.payload, &buffer[someip::MESSAGE_HEADER_SIZE]);
    EXPECT_EQ(0, std::memcmp(message.payload, payload, sizeof(payload)));
}

TEST(SomeIpMessageTest, EncodeEmptyPayload)
{
    someip::Header const header = makeRequestHeader();
    std::uint8_t buffer[16]     = {};
    std::size_t written         = 0U;

    ASSERT_EQ(
        someip::encode(header, nullptr, 0U, buffer, sizeof(buffer), written), someip::Status::Ok);
    EXPECT_EQ(written, someip::MESSAGE_HEADER_SIZE);

    someip::Message message;
    ASSERT_EQ(someip::decode(buffer, written, message), someip::Status::Ok);
    EXPECT_EQ(message.payloadSize, 0U);
}

TEST(SomeIpMessageTest, EncodeRejectsTooSmallBuffer)
{
    someip::Header const header  = makeRequestHeader();
    std::uint8_t const payload[] = {0x01U, 0x02U};
    std::uint8_t buffer[17]      = {};
    std::size_t written          = 0U;

    EXPECT_EQ(
        someip::encode(header, payload, sizeof(payload), buffer, sizeof(buffer), written),
        someip::Status::BufferTooSmall);
    EXPECT_EQ(written, 0U);
}

TEST(SomeIpMessageTest, EncodeRejectsInvalidArguments)
{
    someip::Header const header = makeRequestHeader();
    std::uint8_t buffer[32]     = {};
    std::size_t written         = 0U;

    EXPECT_EQ(
        someip::encode(header, nullptr, 1U, buffer, sizeof(buffer), written),
        someip::Status::InvalidArgument);
    EXPECT_EQ(
        someip::encode(header, buffer, 1U, nullptr, sizeof(buffer), written),
        someip::Status::InvalidArgument);
}

TEST(SomeIpMessageTest, EncodeRejectsInvalidMessageType)
{
    someip::Header header   = makeRequestHeader();
    header.messageType      = static_cast<someip::MessageType>(0x03U);
    std::uint8_t buffer[16] = {};
    std::size_t written     = 0U;

    EXPECT_EQ(
        someip::encode(header, nullptr, 0U, buffer, sizeof(buffer), written),
        someip::Status::InvalidMessageType);
}

TEST(SomeIpMessageTest, EncodeRejectsInvalidReturnCode)
{
    someip::Header header   = makeRequestHeader();
    header.messageType      = someip::MessageType::Error;
    header.returnCode       = static_cast<someip::ReturnCode>(0x10U);
    std::uint8_t buffer[16] = {};
    std::size_t written     = 0U;

    EXPECT_EQ(
        someip::encode(header, nullptr, 0U, buffer, sizeof(buffer), written),
        someip::Status::InvalidReturnCode);
}

TEST(SomeIpMessageTest, EncodeRejectsErrorReturnCodeOnRequest)
{
    someip::Header header   = makeRequestHeader();
    header.returnCode       = someip::ReturnCode::NotOk;
    std::uint8_t buffer[16] = {};
    std::size_t written     = 0U;

    EXPECT_EQ(
        someip::encode(header, nullptr, 0U, buffer, sizeof(buffer), written),
        someip::Status::InvalidReturnCode);
}

TEST(SomeIpMessageTest, ErrorMessageAcceptsErrorReturnCode)
{
    someip::Header header   = makeRequestHeader();
    header.messageType      = someip::MessageType::Error;
    header.returnCode       = someip::ReturnCode::UnknownService;
    std::uint8_t buffer[16] = {};
    std::size_t written     = 0U;

    ASSERT_EQ(
        someip::encode(header, nullptr, 0U, buffer, sizeof(buffer), written), someip::Status::Ok);

    someip::Message message;
    ASSERT_EQ(someip::decode(buffer, written, message), someip::Status::Ok);
    EXPECT_EQ(message.header.messageType, someip::MessageType::Error);
    EXPECT_EQ(message.header.returnCode, someip::ReturnCode::UnknownService);
}

TEST(SomeIpMessageTest, DecodeRejectsTooSmallBuffer)
{
    std::uint8_t buffer[15] = {};
    someip::Message message;

    EXPECT_EQ(someip::decode(buffer, sizeof(buffer), message), someip::Status::BufferTooSmall);
}

TEST(SomeIpMessageTest, DecodeRejectsInvalidLength)
{
    std::uint8_t buffer[16] = {};
    someip::Message message;
    buffer[14] = static_cast<std::uint8_t>(someip::MessageType::Request);

    // Length below the minimal 8 bytes.
    buffer[7] = 0x07U;
    EXPECT_EQ(someip::decode(buffer, sizeof(buffer), message), someip::Status::LengthMismatch);

    // Length larger than the actual buffer.
    buffer[7] = 0x09U;
    EXPECT_EQ(someip::decode(buffer, sizeof(buffer), message), someip::Status::LengthMismatch);

    // Length smaller than the actual buffer.
    buffer[7] = 0x07U;
    EXPECT_EQ(someip::decode(buffer, sizeof(buffer), message), someip::Status::LengthMismatch);
}

TEST(SomeIpMessageTest, DecodeRejectsInvalidMessageType)
{
    std::uint8_t buffer[16] = {};
    someip::Message message;
    buffer[7]  = 0x08U;
    buffer[14] = 0x42U;

    EXPECT_EQ(someip::decode(buffer, sizeof(buffer), message), someip::Status::InvalidMessageType);
}

TEST(SomeIpMessageTest, DecodeRejectsInvalidReturnCode)
{
    std::uint8_t buffer[16] = {};
    someip::Message message;
    buffer[7]  = 0x08U;
    buffer[14] = static_cast<std::uint8_t>(someip::MessageType::Request);
    buffer[15] = 0x10U;

    EXPECT_EQ(someip::decode(buffer, sizeof(buffer), message), someip::Status::InvalidReturnCode);
}

TEST(SomeIpMessageTest, DecodeRejectsErrorReturnCodeOnResponse)
{
    std::uint8_t buffer[16] = {};
    someip::Message message;
    buffer[7]  = 0x08U;
    buffer[14] = static_cast<std::uint8_t>(someip::MessageType::Response);
    buffer[15] = static_cast<std::uint8_t>(someip::ReturnCode::Timeout);

    EXPECT_EQ(someip::decode(buffer, sizeof(buffer), message), someip::Status::InvalidReturnCode);
}

TEST(SomeIpMessageTest, ReturnCodeValidationCoversDefinedAndServiceRanges)
{
    EXPECT_TRUE(someip::isValidReturnCode(0x00U));
    EXPECT_TRUE(someip::isValidReturnCode(0x0FU));
    EXPECT_TRUE(someip::isValidReturnCode(0x20U));
    EXPECT_TRUE(someip::isValidReturnCode(0x5EU));
    EXPECT_FALSE(someip::isValidReturnCode(0x10U));
    EXPECT_FALSE(someip::isValidReturnCode(0x1FU));
    EXPECT_FALSE(someip::isValidReturnCode(0x5FU));
    EXPECT_FALSE(someip::isValidReturnCode(0xFFU));
}
