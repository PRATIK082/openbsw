/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <deltaupdate/DeltaUpdate.h>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <random>
#include <vector>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <persistence/Crc.h>

namespace
{

using deltaupdate::Status;

std::uint16_t readU16(std::vector<std::uint8_t> const& data, std::size_t offset)
{
    return static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(data[offset])
        | static_cast<std::uint16_t>(static_cast<std::uint16_t>(data[offset + 1U]) << 8U));
}

std::uint32_t readU32(std::vector<std::uint8_t> const& data, std::size_t offset)
{
    return static_cast<std::uint32_t>(data[offset])
           | (static_cast<std::uint32_t>(data[offset + 1U]) << 8U)
           | (static_cast<std::uint32_t>(data[offset + 2U]) << 16U)
           | (static_cast<std::uint32_t>(data[offset + 3U]) << 24U);
}

void appendU16(std::vector<std::uint8_t>& data, std::uint16_t value)
{
    data.push_back(static_cast<std::uint8_t>(value & 0xFFU));
    data.push_back(static_cast<std::uint8_t>((value >> 8U) & 0xFFU));
}

void appendU32(std::vector<std::uint8_t>& data, std::uint32_t value)
{
    for (std::uint8_t i = 0U; i < 4U; ++i)
    {
        data.push_back(static_cast<std::uint8_t>((value >> (8U * i)) & 0xFFU));
    }
}

void appendI64(std::vector<std::uint8_t>& data, std::int64_t value)
{
    std::uint64_t const raw = static_cast<std::uint64_t>(value);
    for (std::uint8_t i = 0U; i < 8U; ++i)
    {
        data.push_back(static_cast<std::uint8_t>((raw >> (8U * i)) & 0xFFU));
    }
}

void writeU32(std::vector<std::uint8_t>& data, std::size_t offset, std::uint32_t value)
{
    for (std::uint8_t i = 0U; i < 4U; ++i)
    {
        data[offset + i] = static_cast<std::uint8_t>((value >> (8U * i)) & 0xFFU);
    }
}

std::vector<std::uint8_t> randomBytes(std::size_t size, std::uint32_t seed)
{
    std::mt19937 generator(seed);
    std::uniform_int_distribution<std::uint32_t> distribution(0U, 255U);
    std::vector<std::uint8_t> data(size);
    for (std::uint8_t& byte : data)
    {
        byte = static_cast<std::uint8_t>(distribution(generator));
    }
    return data;
}

Status createDeltaInto(std::vector<std::uint8_t> const& oldData,
                       std::vector<std::uint8_t> const& newData,
                       std::vector<std::uint8_t>& delta,
                       std::size_t capacityPadding = 256U)
{
    delta.assign((newData.size() * 2U) + capacityPadding, 0U);
    std::size_t length = 0U;
    Status const status = deltaupdate::createDelta(oldData.data(),
                                                   oldData.size(),
                                                   newData.data(),
                                                   newData.size(),
                                                   delta.data(),
                                                   delta.size(),
                                                   length);
    delta.resize((status == Status::Ok) ? length : 0U);
    return status;
}

Status applyDeltaInto(std::vector<std::uint8_t> const& oldData,
                      std::vector<std::uint8_t> const& delta,
                      std::vector<std::uint8_t>& output,
                      std::size_t capacity)
{
    output.assign(capacity, 0xA5U);
    std::size_t length = 0U;
    Status const status = deltaupdate::applyDelta(oldData.data(),
                                                  oldData.size(),
                                                  delta.data(),
                                                  delta.size(),
                                                  output.data(),
                                                  capacity,
                                                  length);
    output.resize((status == Status::Ok) ? length : 0U);
    return status;
}

} // namespace

TEST(DeltaUpdateTest, IdenticalDataProducesTinyDelta)
{
    std::vector<std::uint8_t> const data = randomBytes(8192U, 1U);

    std::vector<std::uint8_t> delta;
    ASSERT_EQ(createDeltaInto(data, data, delta), Status::Ok);
    EXPECT_LT(delta.size(), data.size() / 10U);

    std::vector<std::uint8_t> output;
    ASSERT_EQ(applyDeltaInto(data, delta, output, data.size()), Status::Ok);
    EXPECT_EQ(output, data);
}

TEST(DeltaUpdateTest, AppendedData)
{
    std::vector<std::uint8_t> const base     = randomBytes(4096U, 2U);
    std::vector<std::uint8_t> const appended = randomBytes(1024U, 3U);
    std::vector<std::uint8_t> newData        = base;
    newData.insert(newData.end(), appended.begin(), appended.end());

    std::vector<std::uint8_t> delta;
    ASSERT_EQ(createDeltaInto(base, newData, delta), Status::Ok);
    EXPECT_LT(delta.size(), newData.size() / 2U);

    std::vector<std::uint8_t> output;
    ASSERT_EQ(applyDeltaInto(base, delta, output, newData.size()), Status::Ok);
    EXPECT_EQ(output, newData);
}

TEST(DeltaUpdateTest, ShiftedDataUsesSeekOffsets)
{
    std::vector<std::uint8_t> const base   = randomBytes(4096U, 4U);
    std::vector<std::uint8_t> const prefix = randomBytes(64U, 5U);
    std::vector<std::uint8_t> newData      = prefix;
    newData.insert(newData.end(), base.begin(), base.end());

    std::vector<std::uint8_t> delta;
    ASSERT_EQ(createDeltaInto(base, newData, delta), Status::Ok);
    // Without seek offsets the shifted image would need about newData.size()
    // literal bytes.
    EXPECT_LT(delta.size(), newData.size() / 4U);

    std::vector<std::uint8_t> output;
    ASSERT_EQ(applyDeltaInto(base, delta, output, newData.size()), Status::Ok);
    EXPECT_EQ(output, newData);
}

TEST(DeltaUpdateTest, InsertionInTheMiddle)
{
    std::vector<std::uint8_t> const base    = randomBytes(4096U, 6U);
    std::vector<std::uint8_t> const inserted = randomBytes(100U, 7U);
    std::vector<std::uint8_t> newData       = base;
    newData.insert(newData.begin() + 2048, inserted.begin(), inserted.end());

    std::vector<std::uint8_t> delta;
    ASSERT_EQ(createDeltaInto(base, newData, delta), Status::Ok);
    EXPECT_LT(delta.size(), newData.size() / 2U);

    std::vector<std::uint8_t> output;
    ASSERT_EQ(applyDeltaInto(base, delta, output, newData.size()), Status::Ok);
    EXPECT_EQ(output, newData);
}

TEST(DeltaUpdateTest, ModifiedImageRoundTrip)
{
    std::vector<std::uint8_t> oldData = randomBytes(4096U, 8U);
    std::vector<std::uint8_t> newData = oldData;
    for (std::size_t i = 0U; i < newData.size(); i += 97U)
    {
        newData[i] = static_cast<std::uint8_t>(newData[i] ^ 0x5AU);
    }
    newData.insert(newData.begin() + 1000, 40U, 0x77U);
    newData.erase(newData.begin() + 3000, newData.begin() + 3100);
    std::vector<std::uint8_t> const tail = randomBytes(200U, 9U);
    newData.insert(newData.end(), tail.begin(), tail.end());

    std::vector<std::uint8_t> delta;
    ASSERT_EQ(createDeltaInto(oldData, newData, delta), Status::Ok);
    EXPECT_LT(delta.size(), newData.size());

    std::vector<std::uint8_t> output;
    ASSERT_EQ(applyDeltaInto(oldData, delta, output, newData.size()), Status::Ok);
    EXPECT_EQ(output, newData);
}

TEST(DeltaUpdateTest, EmptyOldImage)
{
    std::vector<std::uint8_t> const empty;
    std::vector<std::uint8_t> const newData = randomBytes(300U, 10U);

    std::vector<std::uint8_t> delta;
    ASSERT_EQ(createDeltaInto(empty, newData, delta), Status::Ok);

    std::vector<std::uint8_t> output;
    ASSERT_EQ(applyDeltaInto(empty, delta, output, newData.size()), Status::Ok);
    EXPECT_EQ(output, newData);
}

TEST(DeltaUpdateTest, EmptyNewImage)
{
    std::vector<std::uint8_t> const oldData = randomBytes(300U, 11U);
    std::vector<std::uint8_t> const empty;

    std::vector<std::uint8_t> delta;
    ASSERT_EQ(createDeltaInto(oldData, empty, delta), Status::Ok);
    EXPECT_EQ(delta.size(), deltaupdate::HEADER_SIZE);

    std::size_t length = 123U;
    EXPECT_EQ(deltaupdate::applyDelta(oldData.data(),
                                      oldData.size(),
                                      delta.data(),
                                      delta.size(),
                                      nullptr,
                                      0U,
                                      length),
              Status::Ok);
    EXPECT_EQ(length, 0U);
}

TEST(DeltaUpdateTest, HeaderFields)
{
    std::vector<std::uint8_t> const oldData = randomBytes(128U, 12U);
    std::vector<std::uint8_t> const newData = randomBytes(256U, 13U);

    std::vector<std::uint8_t> delta;
    ASSERT_EQ(createDeltaInto(oldData, newData, delta), Status::Ok);
    ASSERT_GE(delta.size(), deltaupdate::HEADER_SIZE);

    for (std::size_t i = 0U; i < sizeof(deltaupdate::MAGIC); ++i)
    {
        EXPECT_EQ(delta[i], deltaupdate::MAGIC[i]);
    }
    EXPECT_EQ(readU16(delta, 4U), deltaupdate::FORMAT_VERSION);
    EXPECT_EQ(readU16(delta, 6U), 0U);
    EXPECT_EQ(static_cast<std::size_t>(readU32(delta, 8U)), oldData.size());
    EXPECT_EQ(static_cast<std::size_t>(readU32(delta, 12U)), newData.size());
    EXPECT_EQ(readU32(delta, 16U), persistence::crc32Ieee(newData.data(), newData.size()));
}

TEST(DeltaUpdateTest, CreateRespectsExactCapacity)
{
    std::vector<std::uint8_t> const oldData = randomBytes(512U, 14U);
    std::vector<std::uint8_t> newData       = oldData;
    newData[7U]                            = static_cast<std::uint8_t>(newData[7U] ^ 0x11U);

    std::vector<std::uint8_t> delta;
    ASSERT_EQ(createDeltaInto(oldData, newData, delta), Status::Ok);
    ASSERT_GT(delta.size(), 0U);

    std::vector<std::uint8_t> tight(delta.size(), 0U);
    std::size_t length = 0U;
    EXPECT_EQ(deltaupdate::createDelta(oldData.data(),
                                       oldData.size(),
                                       newData.data(),
                                       newData.size(),
                                       tight.data(),
                                       tight.size(),
                                       length),
              Status::Ok);
    EXPECT_EQ(length, delta.size());
    EXPECT_EQ(tight, delta);

    std::vector<std::uint8_t> tooSmall(delta.size() - 1U, 0U);
    EXPECT_EQ(deltaupdate::createDelta(oldData.data(),
                                       oldData.size(),
                                       newData.data(),
                                       newData.size(),
                                       tooSmall.data(),
                                       tooSmall.size(),
                                       length),
              Status::CapacityTooSmall);
    EXPECT_EQ(length, 0U);
}

TEST(DeltaUpdateTest, ApplyRespectsCapacity)
{
    std::vector<std::uint8_t> const oldData = randomBytes(512U, 15U);
    std::vector<std::uint8_t> newData       = oldData;
    newData[3U]                            = static_cast<std::uint8_t>(newData[3U] ^ 0x22U);

    std::vector<std::uint8_t> delta;
    ASSERT_EQ(createDeltaInto(oldData, newData, delta), Status::Ok);
    ASSERT_GT(newData.size(), 1U);

    std::vector<std::uint8_t> output(newData.size() - 1U, 0xA5U);
    std::size_t length = 99U;
    EXPECT_EQ(deltaupdate::applyDelta(oldData.data(),
                                      oldData.size(),
                                      delta.data(),
                                      delta.size(),
                                      output.data(),
                                      output.size(),
                                      length),
              Status::CapacityTooSmall);
    EXPECT_EQ(length, 0U);
    EXPECT_EQ(output, std::vector<std::uint8_t>(newData.size() - 1U, 0xA5U));

    std::vector<std::uint8_t> exact(newData.size(), 0U);
    EXPECT_EQ(deltaupdate::applyDelta(oldData.data(),
                                      oldData.size(),
                                      delta.data(),
                                      delta.size(),
                                      exact.data(),
                                      exact.size(),
                                      length),
              Status::Ok);
    EXPECT_EQ(length, newData.size());
    EXPECT_EQ(exact, newData);
}

TEST(DeltaUpdateTest, TruncatedDeltaIsRejected)
{
    std::vector<std::uint8_t> const oldData = randomBytes(256U, 16U);
    std::vector<std::uint8_t> newData       = oldData;
    std::vector<std::uint8_t> const tail    = randomBytes(64U, 17U);
    newData.insert(newData.end(), tail.begin(), tail.end());

    std::vector<std::uint8_t> delta;
    ASSERT_EQ(createDeltaInto(oldData, newData, delta), Status::Ok);
    ASSERT_GT(delta.size(), deltaupdate::HEADER_SIZE);

    std::vector<std::uint8_t> output(newData.size(), 0U);
    for (std::size_t length = 0U; length < delta.size(); ++length)
    {
        std::vector<std::uint8_t> const truncated(delta.begin(), delta.begin() + length);
        std::size_t outLength = 1234U;
        Status const status  = deltaupdate::applyDelta(oldData.data(),
                                                       oldData.size(),
                                                       truncated.data(),
                                                       truncated.size(),
                                                       output.data(),
                                                       output.size(),
                                                       outLength);
        EXPECT_NE(status, Status::Ok) << "truncated to " << length << " bytes";
        EXPECT_EQ(outLength, 0U) << "truncated to " << length << " bytes";
    }
}

TEST(DeltaUpdateTest, CorruptHeaderFields)
{
    std::vector<std::uint8_t> const oldData = randomBytes(512U, 18U);
    std::vector<std::uint8_t> newData       = oldData;
    newData[100U]                          = static_cast<std::uint8_t>(newData[100U] ^ 0xFFU);

    std::vector<std::uint8_t> delta;
    ASSERT_EQ(createDeltaInto(oldData, newData, delta), Status::Ok);
    ASSERT_GT(delta.size(), deltaupdate::HEADER_SIZE);

    std::vector<std::uint8_t> output;
    {
        std::vector<std::uint8_t> corrupt = delta;
        corrupt[0U] ^= 0xFFU;
        EXPECT_EQ(applyDeltaInto(oldData, corrupt, output, newData.size()), Status::InvalidHeader);
    }
    {
        std::vector<std::uint8_t> corrupt = delta;
        corrupt[4U] ^= 0xFFU;
        EXPECT_EQ(applyDeltaInto(oldData, corrupt, output, newData.size()), Status::InvalidHeader);
    }
    {
        std::vector<std::uint8_t> corrupt = delta;
        writeU32(corrupt, 8U, readU32(corrupt, 8U) + 1U);
        EXPECT_EQ(applyDeltaInto(oldData, corrupt, output, newData.size()), Status::InvalidHeader);
    }
    {
        std::vector<std::uint8_t> corrupt = delta;
        writeU32(corrupt, 12U, readU32(corrupt, 12U) + 1U);
        EXPECT_EQ(applyDeltaInto(oldData, corrupt, output, newData.size()),
                  Status::CapacityTooSmall);
    }
    {
        std::vector<std::uint8_t> corrupt = delta;
        writeU32(corrupt, 12U, readU32(corrupt, 12U) - 1U);
        EXPECT_EQ(applyDeltaInto(oldData, corrupt, output, newData.size()), Status::CorruptDelta);
    }
    {
        std::vector<std::uint8_t> corrupt = delta;
        corrupt[16U] ^= 0xFFU;
        EXPECT_EQ(applyDeltaInto(oldData, corrupt, output, newData.size()), Status::CrcMismatch);
    }
}

TEST(DeltaUpdateTest, CorruptedPayloadNeverYieldsWrongImage)
{
    std::vector<std::uint8_t> const oldData = randomBytes(1024U, 19U);
    std::vector<std::uint8_t> newData       = oldData;
    newData[10U]                           = static_cast<std::uint8_t>(newData[10U] ^ 0x5AU);
    newData[500U]                          = static_cast<std::uint8_t>(newData[500U] ^ 0xA5U);
    newData.insert(newData.begin() + 700, 50U, 0x33U);

    std::vector<std::uint8_t> delta;
    ASSERT_EQ(createDeltaInto(oldData, newData, delta), Status::Ok);

    std::vector<std::uint8_t> output(newData.size(), 0U);
    for (std::size_t i = deltaupdate::HEADER_SIZE; i < delta.size(); ++i)
    {
        std::vector<std::uint8_t> corrupt = delta;
        corrupt[i] ^= 0xFFU;

        std::size_t outLength = 0U;
        Status const status  = deltaupdate::applyDelta(oldData.data(),
                                                       oldData.size(),
                                                       corrupt.data(),
                                                       corrupt.size(),
                                                       output.data(),
                                                       output.size(),
                                                       outLength);
        if (status == Status::Ok)
        {
            EXPECT_EQ(outLength, newData.size()) << "corrupted byte " << i;
            EXPECT_EQ(output, newData) << "corrupted byte " << i;
        }
    }
}

TEST(DeltaUpdateTest, RandomGarbageIsRejected)
{
    std::vector<std::uint8_t> const oldData = randomBytes(128U, 22U);
    std::mt19937 generator(23U);
    std::uniform_int_distribution<std::uint32_t> distribution(0U, 255U);
    std::vector<std::uint8_t> output(256U, 0U);

    for (std::size_t length = 0U; length < 128U; ++length)
    {
        std::vector<std::uint8_t> garbage(length);
        for (std::uint8_t& byte : garbage)
        {
            byte = static_cast<std::uint8_t>(distribution(generator));
        }

        std::size_t outLength = 0U;
        Status const status  = deltaupdate::applyDelta(oldData.data(),
                                                       oldData.size(),
                                                       garbage.data(),
                                                       garbage.size(),
                                                       output.data(),
                                                       output.size(),
                                                       outLength);
        EXPECT_NE(status, Status::Ok) << "garbage length " << length;
        EXPECT_EQ(outLength, 0U) << "garbage length " << length;
    }
}

TEST(DeltaUpdateTest, HandCraftedDeltaIsApplied)
{
    std::vector<std::uint8_t> const oldData = {10U, 20U, 30U, 40U};
    std::vector<std::uint8_t> const newData = {11U, 22U, 33U, 44U};

    std::vector<std::uint8_t> delta;
    delta.insert(delta.end(), std::begin(deltaupdate::MAGIC), std::end(deltaupdate::MAGIC));
    appendU16(delta, deltaupdate::FORMAT_VERSION);
    appendU16(delta, 0U);
    appendU32(delta, static_cast<std::uint32_t>(oldData.size()));
    appendU32(delta, static_cast<std::uint32_t>(newData.size()));
    appendU32(delta, persistence::crc32Ieee(newData.data(), newData.size()));
    appendU32(delta, 4U); // diff length
    appendU32(delta, 0U); // extra length
    appendI64(delta, 0);  // seek
    delta.push_back(1U); // literal tag
    delta.push_back(4U); // varint length
    delta.push_back(1U);
    delta.push_back(2U);
    delta.push_back(3U);
    delta.push_back(4U);

    std::vector<std::uint8_t> output;
    ASSERT_EQ(applyDeltaInto(oldData, delta, output, newData.size()), Status::Ok);
    EXPECT_EQ(output, newData);

    delta.back() ^= 0xFFU; // structurally valid, wrong reconstructed byte
    EXPECT_EQ(applyDeltaInto(oldData, delta, output, newData.size()), Status::CrcMismatch);
}

TEST(DeltaUpdateTest, HandCraftedSeekAndZeroRun)
{
    std::vector<std::uint8_t> const oldData = {'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H'};
    std::vector<std::uint8_t> const newData = {'E', 'F', 'G', 'H', 'A', 'B', 'C', 'D'};

    std::vector<std::uint8_t> delta;
    delta.insert(delta.end(), std::begin(deltaupdate::MAGIC), std::end(deltaupdate::MAGIC));
    appendU16(delta, deltaupdate::FORMAT_VERSION);
    appendU16(delta, 0U);
    appendU32(delta, static_cast<std::uint32_t>(oldData.size()));
    appendU32(delta, static_cast<std::uint32_t>(newData.size()));
    appendU32(delta, persistence::crc32Ieee(newData.data(), newData.size()));
    // Seek four bytes forward without producing output.
    appendU32(delta, 0U);
    appendU32(delta, 0U);
    appendI64(delta, 4);
    // Copy "EFGH" as a zero diff run and seek back to the start.
    appendU32(delta, 4U);
    appendU32(delta, 0U);
    appendI64(delta, -8);
    delta.push_back(0U); // zero-run tag
    delta.push_back(4U); // varint length
    // Copy "ABCD" as a zero diff run.
    appendU32(delta, 4U);
    appendU32(delta, 0U);
    appendI64(delta, 0);
    delta.push_back(0U);
    delta.push_back(4U);

    std::vector<std::uint8_t> output;
    ASSERT_EQ(applyDeltaInto(oldData, delta, output, newData.size()), Status::Ok);
    EXPECT_EQ(output, newData);
}

TEST(DeltaUpdateTest, InvalidArguments)
{
    std::uint8_t buffer[64] = {};
    std::size_t length     = 0U;

    EXPECT_EQ(deltaupdate::createDelta(nullptr, 1U, buffer, 1U, buffer, sizeof(buffer), length),
              Status::InvalidArgument);
    EXPECT_EQ(deltaupdate::createDelta(buffer, 1U, nullptr, 1U, buffer, sizeof(buffer), length),
              Status::InvalidArgument);
    EXPECT_EQ(deltaupdate::createDelta(buffer, 1U, buffer, 1U, nullptr, 0U, length),
              Status::InvalidArgument);
    EXPECT_EQ(length, 0U);

    // Null data is valid when the matching size is zero.
    EXPECT_EQ(deltaupdate::createDelta(nullptr, 0U, nullptr, 0U, buffer, sizeof(buffer), length),
              Status::Ok);
    EXPECT_EQ(length, deltaupdate::HEADER_SIZE);

    std::vector<std::uint8_t> const oldData = randomBytes(16U, 20U);
    std::vector<std::uint8_t> delta;
    ASSERT_EQ(createDeltaInto(oldData, oldData, delta), Status::Ok);

    EXPECT_EQ(deltaupdate::applyDelta(nullptr, 1U, delta.data(), delta.size(), buffer,
                                      sizeof(buffer), length),
              Status::InvalidArgument);
    EXPECT_EQ(deltaupdate::applyDelta(oldData.data(), oldData.size(), nullptr, 0U, buffer,
                                      sizeof(buffer), length),
              Status::InvalidArgument);
    EXPECT_EQ(deltaupdate::applyDelta(oldData.data(), oldData.size(), delta.data(), delta.size(),
                                      nullptr, oldData.size(), length),
              Status::InvalidArgument);
    EXPECT_EQ(length, 0U);
}

#if SIZE_MAX > UINT32_MAX
TEST(DeltaUpdateTest, OversizedImagesAreRejected)
{
    std::vector<std::uint8_t> const data = randomBytes(16U, 21U);
    std::vector<std::uint8_t> output(64U, 0U);
    std::size_t length = 0U;

    std::size_t const oversized = static_cast<std::size_t>(
        std::numeric_limits<std::uint32_t>::max()) + 1U;
    EXPECT_EQ(deltaupdate::createDelta(data.data(), oversized, data.data(), data.size(),
                                       output.data(), output.size(), length),
              Status::InvalidArgument);
    EXPECT_EQ(deltaupdate::createDelta(data.data(), data.size(), data.data(), oversized,
                                       output.data(), output.size(), length),
              Status::InvalidArgument);
    EXPECT_EQ(length, 0U);
}
#endif

class DeltaUpdateRoundTrip : public ::testing::TestWithParam<std::size_t>
{};

TEST_P(DeltaUpdateRoundTrip, RandomImages)
{
    std::size_t const size               = GetParam();
    std::vector<std::uint8_t> const oldData =
        randomBytes(size, static_cast<std::uint32_t>(size) + 100U);
    std::vector<std::uint8_t> const newData =
        randomBytes(size, static_cast<std::uint32_t>(size) + 200U);

    std::vector<std::uint8_t> delta;
    ASSERT_EQ(createDeltaInto(oldData, newData, delta), Status::Ok);

    std::vector<std::uint8_t> output;
    ASSERT_EQ(applyDeltaInto(oldData, delta, output, newData.size()), Status::Ok);
    EXPECT_EQ(output, newData);
}

INSTANTIATE_TEST_SUITE_P(Sizes,
                         DeltaUpdateRoundTrip,
                         ::testing::Values(0U,
                                           1U,
                                           2U,
                                           7U,
                                           8U,
                                           9U,
                                           100U,
                                           1024U,
                                           4096U));
