/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include "someip/Payload.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <string>

namespace
{

etl::string_view viewOf(char const* const text) { return etl::string_view(text); }

} // namespace

TEST(SomeIpPayloadTest, WriteAndReadPrimitives)
{
    std::uint8_t buffer[32] = {};
    someip::PayloadWriter writer(buffer, sizeof(buffer));

    ASSERT_EQ(writer.writeU8(0x12U), someip::Status::Ok);
    ASSERT_EQ(writer.writeU16(0x3456U), someip::Status::Ok);
    ASSERT_EQ(writer.writeU32(0x789ABCDEU), someip::Status::Ok);
    ASSERT_EQ(writer.writeF32(1.5F), someip::Status::Ok);
    EXPECT_EQ(writer.size(), 11U);

    EXPECT_EQ(buffer[0], 0x12U);
    EXPECT_EQ(buffer[1], 0x34U);
    EXPECT_EQ(buffer[2], 0x56U);
    EXPECT_EQ(buffer[3], 0x78U);
    EXPECT_EQ(buffer[4], 0x9AU);
    EXPECT_EQ(buffer[5], 0xBCU);
    EXPECT_EQ(buffer[6], 0xDEU);
    EXPECT_EQ(buffer[7], 0x3FU);
    EXPECT_EQ(buffer[8], 0xC0U);
    EXPECT_EQ(buffer[9], 0x00U);
    EXPECT_EQ(buffer[10], 0x00U);

    someip::PayloadReader reader(buffer, writer.size());
    std::uint8_t u8   = 0U;
    std::uint16_t u16 = 0U;
    std::uint32_t u32 = 0U;
    float f32         = 0.0F;
    ASSERT_EQ(reader.readU8(u8), someip::Status::Ok);
    ASSERT_EQ(reader.readU16(u16), someip::Status::Ok);
    ASSERT_EQ(reader.readU32(u32), someip::Status::Ok);
    ASSERT_EQ(reader.readF32(f32), someip::Status::Ok);
    EXPECT_EQ(u8, 0x12U);
    EXPECT_EQ(u16, 0x3456U);
    EXPECT_EQ(u32, 0x789ABCDEU);
    EXPECT_FLOAT_EQ(f32, 1.5F);
    EXPECT_TRUE(reader.atEnd());
}

TEST(SomeIpPayloadTest, WriterBoundsAreChecked)
{
    std::uint8_t buffer[3] = {};
    someip::PayloadWriter writer(buffer, sizeof(buffer));

    EXPECT_EQ(writer.writeU32(0x12345678U), someip::Status::BufferTooSmall);
    EXPECT_EQ(writer.size(), 0U);

    ASSERT_EQ(writer.writeU16(0x1234U), someip::Status::Ok);
    EXPECT_EQ(writer.writeU16(0x5678U), someip::Status::BufferTooSmall);
    EXPECT_EQ(writer.size(), 2U);
    EXPECT_EQ(writer.remaining(), 1U);

    writer.reset();
    EXPECT_EQ(writer.size(), 0U);
    EXPECT_EQ(writer.remaining(), 3U);
}

TEST(SomeIpPayloadTest, ReaderBoundsAreChecked)
{
    std::uint8_t const buffer[2] = {0x12U, 0x34U};
    someip::PayloadReader reader(buffer, sizeof(buffer));

    std::uint32_t value = 0U;
    EXPECT_EQ(reader.readU32(value), someip::Status::BufferTooSmall);
    EXPECT_EQ(reader.position(), 0U);

    std::uint16_t u16 = 0U;
    ASSERT_EQ(reader.readU16(u16), someip::Status::Ok);
    EXPECT_EQ(u16, 0x1234U);
    EXPECT_TRUE(reader.atEnd());
    std::uint8_t u8 = 0U;
    EXPECT_EQ(reader.readU8(u8), someip::Status::BufferTooSmall);
}

TEST(SomeIpPayloadTest, BytesAndFixedArrays)
{
    std::uint8_t buffer[8] = {};
    someip::PayloadWriter writer(buffer, sizeof(buffer));
    std::uint8_t const raw[]                        = {0x01U, 0x02U, 0x03U};
    etl::array<std::uint8_t, 3> const expectedArray = {0x04U, 0x05U, 0x06U};

    ASSERT_EQ(writer.writeBytes(raw, sizeof(raw)), someip::Status::Ok);
    ASSERT_EQ(writer.writeArray(expectedArray), someip::Status::Ok);

    someip::PayloadReader reader(buffer, writer.size());
    etl::array<std::uint8_t, 3> array = {};
    std::uint8_t copy[3]              = {};
    ASSERT_EQ(reader.readBytes(copy, sizeof(copy)), someip::Status::Ok);
    ASSERT_EQ(reader.readArray(array), someip::Status::Ok);
    for (std::size_t i = 0U; i < 3U; ++i)
    {
        EXPECT_EQ(copy[i], raw[i]);
        EXPECT_EQ(array[i], expectedArray[i]);
    }
}

TEST(SomeIpPayloadTest, BytesRejectInvalidArguments)
{
    std::uint8_t buffer[4] = {};
    someip::PayloadWriter writer(buffer, sizeof(buffer));
    EXPECT_EQ(writer.writeBytes(nullptr, 1U), someip::Status::InvalidArgument);
    EXPECT_EQ(writer.writeBytes(nullptr, 0U), someip::Status::Ok);

    someip::PayloadReader reader(buffer, sizeof(buffer));
    EXPECT_EQ(reader.readBytes(nullptr, 1U), someip::Status::InvalidArgument);
    EXPECT_EQ(reader.readBytes(nullptr, 0U), someip::Status::Ok);
}

TEST(SomeIpPayloadTest, StringRoundTripWithPadding)
{
    std::uint8_t buffer[16] = {};
    someip::PayloadWriter writer(buffer, sizeof(buffer));

    ASSERT_EQ(writer.writeString(viewOf("hello")), someip::Status::Ok);
    // 4 byte length + 5 bytes text + 3 bytes padding
    EXPECT_EQ(writer.size(), 12U);
    EXPECT_EQ(buffer[3], 0x05U);
    EXPECT_EQ(buffer[8], 'o');
    EXPECT_EQ(buffer[9], 0x00U);
    EXPECT_EQ(buffer[10], 0x00U);
    EXPECT_EQ(buffer[11], 0x00U);

    someip::PayloadReader reader(buffer, writer.size());
    etl::string_view text;
    ASSERT_EQ(reader.readString(text), someip::Status::Ok);
    EXPECT_EQ(std::string(text.data(), text.size()), "hello");
    EXPECT_TRUE(reader.atEnd());
}

TEST(SomeIpPayloadTest, EmptyStringHasNoPadding)
{
    std::uint8_t buffer[4] = {};
    someip::PayloadWriter writer(buffer, sizeof(buffer));

    ASSERT_EQ(writer.writeString(etl::string_view()), someip::Status::Ok);
    EXPECT_EQ(writer.size(), 4U);

    someip::PayloadReader reader(buffer, writer.size());
    etl::string_view text;
    ASSERT_EQ(reader.readString(text), someip::Status::Ok);
    EXPECT_TRUE(text.empty());
    EXPECT_TRUE(reader.atEnd());
}

TEST(SomeIpPayloadTest, StringWriteRejectsTooSmallBuffer)
{
    std::uint8_t buffer[8] = {};
    someip::PayloadWriter writer(buffer, sizeof(buffer));

    // Needs 4 + 5 + 3 = 12 bytes.
    EXPECT_EQ(writer.writeString(viewOf("hello")), someip::Status::BufferTooSmall);
    EXPECT_EQ(writer.size(), 0U);
}

TEST(SomeIpPayloadTest, ReadStringRejectsTruncatedData)
{
    std::uint8_t const buffer[8] = {0x00U, 0x00U, 0x00U, 0x05U, 'h', 'e', 'l', 'l'};
    someip::PayloadReader reader(buffer, sizeof(buffer));

    etl::string_view text;
    EXPECT_EQ(reader.readString(text), someip::Status::BufferTooSmall);
    EXPECT_EQ(reader.position(), 0U);
}

TEST(SomeIpPayloadTest, ReadStringIntoEtlStringChecksCapacity)
{
    std::uint8_t buffer[12] = {};
    someip::PayloadWriter writer(buffer, sizeof(buffer));
    ASSERT_EQ(writer.writeString(viewOf("hello")), someip::Status::Ok);

    etl::string<8> fitting;
    someip::PayloadReader reader(buffer, writer.size());
    ASSERT_EQ(reader.readString(fitting), someip::Status::Ok);
    EXPECT_STREQ(fitting.c_str(), "hello");

    etl::string<3> tooSmall;
    someip::PayloadReader secondReader(buffer, writer.size());
    EXPECT_EQ(secondReader.readString(tooSmall), someip::Status::BufferTooSmall);
    EXPECT_TRUE(tooSmall.empty());
}
