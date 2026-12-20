/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <dds/RtpsCodec.h>
#include <dds/RtpsTypes.h>

#include <cstdint>
#include <cstring>

#include <gtest/gtest.h>

namespace
{

dds::GuidPrefix makePrefix()
{
    dds::GuidPrefix prefix{};
    for (std::size_t i = 0U; i < prefix.size(); ++i)
    {
        prefix[i] = static_cast<std::uint8_t>(0x10U + i);
    }
    return prefix;
}

dds::EntityId makeWriterId()
{
    return dds::EntityId::fromKey(7U, dds::EntityKind::UserWriterNoKey);
}

dds::EntityId makeReaderId()
{
    return dds::EntityId::fromKey(3U, dds::EntityKind::UserReaderNoKey);
}

} // namespace

TEST(RtpsTypesTest, EntityIdHelpers)
{
    EXPECT_TRUE(dds::entity::PARTICIPANT.isBuiltin());
    EXPECT_EQ(dds::entity::PARTICIPANT.kind(), dds::EntityKind::BuiltinParticipant);
    EXPECT_EQ(dds::entity::PARTICIPANT.key(), 1U);

    EXPECT_TRUE(dds::entity::SPDP_WRITER.isBuiltin());
    EXPECT_EQ(dds::entity::SPDP_WRITER.kind(), dds::EntityKind::BuiltinWriter);
    EXPECT_EQ(dds::entity::SPDP_READER.kind(), dds::EntityKind::BuiltinReader);

    dds::EntityId const userWriter
        = dds::EntityId::fromKey(0x1234U, dds::EntityKind::UserWriterNoKey);
    EXPECT_FALSE(userWriter.isBuiltin());
    EXPECT_EQ(userWriter.key(), 0x1234U);
    EXPECT_EQ(userWriter.bytes[0], 0x00U);
    EXPECT_EQ(userWriter.bytes[1], 0x12U);
    EXPECT_EQ(userWriter.bytes[2], 0x34U);
    EXPECT_NE(userWriter, dds::entity::UNKNOWN);
}

TEST(RtpsTypesTest, SequenceNumberWrapAround)
{
    dds::SequenceNumber sn;
    EXPECT_EQ(sn.value(), 0U);
    sn.increment();
    EXPECT_EQ(sn.value(), 1U);

    sn = dds::SequenceNumber::fromValue(0x00000001ffffffffULL);
    sn.increment();
    EXPECT_EQ(sn.value(), 0x0000000200000000ULL);
    EXPECT_EQ(sn.high, 2);
    EXPECT_EQ(sn.low, 0U);

    EXPECT_LT(dds::SequenceNumber::fromValue(3U), dds::SequenceNumber::fromValue(4U));
    EXPECT_LE(dds::SequenceNumber::fromValue(4U), dds::SequenceNumber::fromValue(4U));
    EXPECT_GT(dds::SequenceNumber::fromValue(5U), dds::SequenceNumber::fromValue(4U));
    EXPECT_EQ(dds::SequenceNumber::fromValue(4U) + 2U, dds::SequenceNumber::fromValue(6U));
}

TEST(RtpsTypesTest, GuidEquality)
{
    dds::Guid const guid{makePrefix(), makeWriterId()};
    dds::Guid const same{makePrefix(), makeWriterId()};
    dds::Guid different{makePrefix(), makeReaderId()};

    EXPECT_EQ(guid, same);
    EXPECT_NE(guid, different);
}

TEST(RtpsHeaderTest, RoundTrip)
{
    dds::RtpsHeader header;
    header.version    = dds::ProtocolVersion{2U, 3U};
    header.vendorId   = dds::VendorId{0x01U, 0x0fU};
    header.guidPrefix = makePrefix();

    std::uint8_t buffer[dds::RtpsHeader::SIZE + 4U] = {};
    std::size_t written                             = 0U;
    ASSERT_EQ(dds::encodeHeader(header, buffer, sizeof(buffer), written), dds::Result::Ok);
    ASSERT_EQ(written, dds::RtpsHeader::SIZE);

    EXPECT_EQ(buffer[0], 'R');
    EXPECT_EQ(buffer[1], 'T');
    EXPECT_EQ(buffer[2], 'P');
    EXPECT_EQ(buffer[3], 'S');
    EXPECT_EQ(buffer[4], 2U);
    EXPECT_EQ(buffer[5], 3U);
    EXPECT_EQ(buffer[6], 0x01U);
    EXPECT_EQ(buffer[7], 0x0fU);
    EXPECT_EQ(buffer[8], 0x10U);
    EXPECT_EQ(buffer[19], 0x1bU);

    dds::RtpsHeader decoded;
    ASSERT_EQ(dds::decodeHeader(buffer, written, decoded), dds::Result::Ok);
    EXPECT_EQ(decoded.version, header.version);
    EXPECT_EQ(decoded.vendorId, header.vendorId);
    EXPECT_EQ(decoded.guidPrefix, header.guidPrefix);
}

TEST(RtpsHeaderTest, RejectsMalformedInput)
{
    std::uint8_t buffer[dds::RtpsHeader::SIZE] = {};
    dds::RtpsHeader header;
    std::size_t written = 0U;
    ASSERT_EQ(dds::encodeHeader(header, buffer, sizeof(buffer), written), dds::Result::Ok);

    EXPECT_EQ(dds::decodeHeader(nullptr, sizeof(buffer), header), dds::Result::InvalidArgument);
    EXPECT_EQ(
        dds::decodeHeader(buffer, dds::RtpsHeader::SIZE - 1U, header), dds::Result::Truncated);

    std::uint8_t badMagic[dds::RtpsHeader::SIZE] = {};
    std::memcpy(badMagic, buffer, sizeof(badMagic));
    badMagic[0] = 'X';
    EXPECT_EQ(dds::decodeHeader(badMagic, sizeof(badMagic), header), dds::Result::InvalidMagic);

    EXPECT_EQ(dds::encodeHeader(header, nullptr, 0U, written), dds::Result::InvalidArgument);
    std::uint8_t small[dds::RtpsHeader::SIZE - 1U] = {};
    EXPECT_EQ(
        dds::encodeHeader(header, small, sizeof(small), written), dds::Result::BufferTooSmall);
    EXPECT_EQ(written, 0U);
}

TEST(RtpsSubmessageTest, DataRoundTrip)
{
    std::uint8_t const payload[] = {0xdeU, 0xadU, 0xbeU, 0xefU, 0x01U};

    dds::DataSubmessage data;
    data.readerId    = makeReaderId();
    data.writerId    = makeWriterId();
    data.writerSN    = dds::SequenceNumber::fromValue(0x0000000100000005ULL);
    data.payload     = payload;
    data.payloadSize = sizeof(payload);

    std::uint8_t buffer[128] = {};
    std::size_t written      = 0U;
    ASSERT_EQ(dds::encodeData(data, buffer, sizeof(buffer), written), dds::Result::Ok);

    dds::SubmessageView view;
    std::size_t consumed = 0U;
    ASSERT_EQ(dds::decodeSubmessage(buffer, written, view, consumed), dds::Result::Ok);
    EXPECT_EQ(consumed, written);
    EXPECT_EQ(view.id, dds::SubmessageId::Data);
    EXPECT_EQ(view.bodySize, written - 4U);

    dds::DataSubmessage decoded;
    ASSERT_EQ(dds::decodeData(view, decoded), dds::Result::Ok);
    EXPECT_EQ(decoded.readerId, data.readerId);
    EXPECT_EQ(decoded.writerId, data.writerId);
    EXPECT_EQ(decoded.writerSN, data.writerSN);
    EXPECT_EQ(decoded.octetsToInlineQos, 16U);
    EXPECT_EQ(decoded.extraFlags, 0U);
    ASSERT_EQ(decoded.payloadSize, sizeof(payload));
    EXPECT_EQ(std::memcmp(decoded.payload, payload, sizeof(payload)), 0);
}

TEST(RtpsSubmessageTest, HeartbeatRoundTrip)
{
    dds::HeartbeatSubmessage heartbeat;
    heartbeat.readerId = makeReaderId();
    heartbeat.writerId = makeWriterId();
    heartbeat.firstSN  = dds::SequenceNumber::fromValue(2U);
    heartbeat.lastSN   = dds::SequenceNumber::fromValue(0x0000000200000001ULL);
    heartbeat.count    = 42;

    std::uint8_t buffer[64] = {};
    std::size_t written     = 0U;
    ASSERT_EQ(dds::encodeHeartbeat(heartbeat, buffer, sizeof(buffer), written), dds::Result::Ok);

    dds::SubmessageView view;
    std::size_t consumed = 0U;
    ASSERT_EQ(dds::decodeSubmessage(buffer, written, view, consumed), dds::Result::Ok);
    EXPECT_EQ(view.id, dds::SubmessageId::Heartbeat);

    dds::HeartbeatSubmessage decoded;
    ASSERT_EQ(dds::decodeHeartbeat(view, decoded), dds::Result::Ok);
    EXPECT_EQ(decoded.readerId, heartbeat.readerId);
    EXPECT_EQ(decoded.writerId, heartbeat.writerId);
    EXPECT_EQ(decoded.firstSN, heartbeat.firstSN);
    EXPECT_EQ(decoded.lastSN, heartbeat.lastSN);
    EXPECT_EQ(decoded.count, heartbeat.count);
}

TEST(RtpsSubmessageTest, AckNackRoundTrip)
{
    dds::AckNackSubmessage ackNack;
    ackNack.readerId   = makeReaderId();
    ackNack.writerId   = makeWriterId();
    ackNack.bitmapBase = dds::SequenceNumber::fromValue(5U);
    ackNack.numBits    = 10U;
    ackNack.setBit(0U);
    ackNack.setBit(3U);
    ackNack.setBit(9U);
    ackNack.count = 7;

    std::uint8_t buffer[64] = {};
    std::size_t written     = 0U;
    ASSERT_EQ(dds::encodeAckNack(ackNack, buffer, sizeof(buffer), written), dds::Result::Ok);

    dds::SubmessageView view;
    std::size_t consumed = 0U;
    ASSERT_EQ(dds::decodeSubmessage(buffer, written, view, consumed), dds::Result::Ok);
    EXPECT_EQ(view.id, dds::SubmessageId::AckNack);

    dds::AckNackSubmessage decoded;
    ASSERT_EQ(dds::decodeAckNack(view, decoded), dds::Result::Ok);
    EXPECT_EQ(decoded.readerId, ackNack.readerId);
    EXPECT_EQ(decoded.writerId, ackNack.writerId);
    EXPECT_EQ(decoded.bitmapBase, ackNack.bitmapBase);
    EXPECT_EQ(decoded.numBits, ackNack.numBits);
    EXPECT_EQ(decoded.count, ackNack.count);
    EXPECT_TRUE(decoded.bit(0U));
    EXPECT_FALSE(decoded.bit(1U));
    EXPECT_TRUE(decoded.bit(3U));
    EXPECT_TRUE(decoded.bit(9U));
    EXPECT_FALSE(decoded.bit(10U));
}

TEST(RtpsSubmessageTest, InfoTimestampRoundTrip)
{
    dds::InfoTimestamp const timestamp{dds::Time{12, 34U}};

    std::uint8_t buffer[32] = {};
    std::size_t written     = 0U;
    ASSERT_EQ(
        dds::encodeInfoTimestamp(timestamp, buffer, sizeof(buffer), written), dds::Result::Ok);

    dds::SubmessageView view;
    std::size_t consumed = 0U;
    ASSERT_EQ(dds::decodeSubmessage(buffer, written, view, consumed), dds::Result::Ok);
    EXPECT_EQ(view.id, dds::SubmessageId::InfoTimestamp);

    dds::InfoTimestamp decoded;
    ASSERT_EQ(dds::decodeInfoTimestamp(view, decoded), dds::Result::Ok);
    EXPECT_EQ(decoded.time, timestamp.time);
}

TEST(RtpsSubmessageTest, MultipleSubmessagesInOneBuffer)
{
    std::uint8_t buffer[256] = {};
    std::size_t offset       = 0U;
    std::size_t written      = 0U;

    dds::InfoTimestamp const timestamp{dds::Time{1, 2U}};
    ASSERT_EQ(
        dds::encodeInfoTimestamp(timestamp, buffer + offset, sizeof(buffer) - offset, written),
        dds::Result::Ok);
    offset += written;

    dds::HeartbeatSubmessage heartbeat;
    heartbeat.writerId = makeWriterId();
    heartbeat.lastSN   = dds::SequenceNumber::fromValue(3U);
    ASSERT_EQ(
        dds::encodeHeartbeat(heartbeat, buffer + offset, sizeof(buffer) - offset, written),
        dds::Result::Ok);
    offset += written;

    dds::AckNackSubmessage ackNack;
    ackNack.numBits = 2U;
    ackNack.setBit(1U);
    ASSERT_EQ(
        dds::encodeAckNack(ackNack, buffer + offset, sizeof(buffer) - offset, written),
        dds::Result::Ok);
    offset += written;

    std::size_t consumedTotal = 0U;
    dds::SubmessageView view;
    std::size_t consumed = 0U;

    ASSERT_EQ(
        dds::decodeSubmessage(buffer + consumedTotal, offset - consumedTotal, view, consumed),
        dds::Result::Ok);
    EXPECT_EQ(view.id, dds::SubmessageId::InfoTimestamp);
    consumedTotal += consumed;

    ASSERT_EQ(
        dds::decodeSubmessage(buffer + consumedTotal, offset - consumedTotal, view, consumed),
        dds::Result::Ok);
    EXPECT_EQ(view.id, dds::SubmessageId::Heartbeat);
    dds::HeartbeatSubmessage heartbeatDecoded;
    ASSERT_EQ(dds::decodeHeartbeat(view, heartbeatDecoded), dds::Result::Ok);
    EXPECT_EQ(heartbeatDecoded.lastSN.value(), 3U);
    consumedTotal += consumed;

    ASSERT_EQ(
        dds::decodeSubmessage(buffer + consumedTotal, offset - consumedTotal, view, consumed),
        dds::Result::Ok);
    EXPECT_EQ(view.id, dds::SubmessageId::AckNack);
    dds::AckNackSubmessage ackNackDecoded;
    ASSERT_EQ(dds::decodeAckNack(view, ackNackDecoded), dds::Result::Ok);
    EXPECT_EQ(ackNackDecoded.numBits, 2U);
    EXPECT_TRUE(ackNackDecoded.bit(1U));
    consumedTotal += consumed;

    EXPECT_EQ(consumedTotal, offset);
}

TEST(RtpsSubmessageTest, RejectsMalformedSubmessages)
{
    dds::SubmessageView view;
    std::size_t consumed = 0U;

    EXPECT_EQ(dds::decodeSubmessage(nullptr, 4U, view, consumed), dds::Result::InvalidArgument);
    std::uint8_t const shortBuffer[3] = {0x15U, 0x01U, 0x00U};
    EXPECT_EQ(
        dds::decodeSubmessage(shortBuffer, sizeof(shortBuffer), view, consumed),
        dds::Result::Truncated);

    std::uint8_t const unknownId[4] = {0x99U, 0x01U, 0x00U, 0x00U};
    EXPECT_EQ(
        dds::decodeSubmessage(unknownId, sizeof(unknownId), view, consumed),
        dds::Result::UnsupportedSubmessage);

    std::uint8_t const bigEndian[4] = {0x09U, 0x00U, 0x00U, 0x00U};
    EXPECT_EQ(
        dds::decodeSubmessage(bigEndian, sizeof(bigEndian), view, consumed),
        dds::Result::UnsupportedEndianness);

    std::uint8_t const inconsistentLength[8] = {0x15U, 0x01U, 0xffU, 0xffU, 0U, 0U, 0U, 0U};
    EXPECT_EQ(
        dds::decodeSubmessage(inconsistentLength, sizeof(inconsistentLength), view, consumed),
        dds::Result::Truncated);
}

TEST(RtpsSubmessageTest, RejectsMalformedBodies)
{
    dds::SubmessageView view;
    std::size_t consumed = 0U;

    // DATA with a body that is too short.
    std::uint8_t const shortData[4 + 10] = {0x15U, 0x01U, 0x0aU, 0x00U};
    ASSERT_EQ(dds::decodeSubmessage(shortData, sizeof(shortData), view, consumed), dds::Result::Ok);
    dds::DataSubmessage data;
    EXPECT_EQ(dds::decodeData(view, data), dds::Result::Truncated);

    // DATA with octetsToInlineQos smaller than the fixed fields.
    std::uint8_t dataBuffer[64] = {};
    dds::DataSubmessage const source;
    std::size_t written = 0U;
    ASSERT_EQ(dds::encodeData(source, dataBuffer, sizeof(dataBuffer), written), dds::Result::Ok);
    dataBuffer[6] = 8U;
    dataBuffer[7] = 0U;
    ASSERT_EQ(dds::decodeSubmessage(dataBuffer, written, view, consumed), dds::Result::Ok);
    EXPECT_EQ(dds::decodeData(view, data), dds::Result::InvalidLength);

    // DATA with octetsToInlineQos beyond the body.
    dataBuffer[6] = 0xffU;
    dataBuffer[7] = 0xffU;
    ASSERT_EQ(dds::decodeSubmessage(dataBuffer, written, view, consumed), dds::Result::Ok);
    EXPECT_EQ(dds::decodeData(view, data), dds::Result::InvalidLength);

    // HEARTBEAT with a body that is too short.
    std::uint8_t const shortHeartbeat[4 + 16] = {0x07U, 0x01U, 0x10U, 0x00U};
    ASSERT_EQ(
        dds::decodeSubmessage(shortHeartbeat, sizeof(shortHeartbeat), view, consumed),
        dds::Result::Ok);
    dds::HeartbeatSubmessage heartbeat;
    EXPECT_EQ(dds::decodeHeartbeat(view, heartbeat), dds::Result::Truncated);

    // ACKNACK announcing more bits than the implementation supports.
    std::uint8_t ackNackBuffer[64] = {};
    dds::AckNackSubmessage const sourceAckNack;
    ASSERT_EQ(
        dds::encodeAckNack(sourceAckNack, ackNackBuffer, sizeof(ackNackBuffer), written),
        dds::Result::Ok);
    // numBits = MAX_ACKNACK_BITS + 1 (little endian at buffer offset 20).
    std::uint32_t const tooManyBits = dds::MAX_ACKNACK_BITS + 1U;
    ackNackBuffer[20]               = static_cast<std::uint8_t>(tooManyBits);
    ackNackBuffer[21]               = static_cast<std::uint8_t>(tooManyBits >> 8U);
    ackNackBuffer[22]               = static_cast<std::uint8_t>(tooManyBits >> 16U);
    ackNackBuffer[23]               = static_cast<std::uint8_t>(tooManyBits >> 24U);
    ASSERT_EQ(dds::decodeSubmessage(ackNackBuffer, written, view, consumed), dds::Result::Ok);
    dds::AckNackSubmessage ackNack;
    EXPECT_EQ(dds::decodeAckNack(view, ackNack), dds::Result::InvalidLength);

    // ACKNACK whose bitmap does not fit into the body: numBits is 32 but the
    // body carries no bitmap word.
    std::uint8_t truncatedBitmap[4 + 24] = {};
    truncatedBitmap[0]                   = 0x06U;
    truncatedBitmap[1]                   = 0x01U;
    truncatedBitmap[2]                   = 24U;
    truncatedBitmap[20]                  = 32U;
    ASSERT_EQ(
        dds::decodeSubmessage(truncatedBitmap, sizeof(truncatedBitmap), view, consumed),
        dds::Result::Ok);
    EXPECT_EQ(dds::decodeAckNack(view, ackNack), dds::Result::Truncated);
}

TEST(RtpsSubmessageTest, RejectsInvalidEncodeArguments)
{
    std::uint8_t buffer[64] = {};
    std::size_t written     = 0U;

    dds::DataSubmessage data;
    data.payload     = buffer;
    data.payloadSize = 1U;
    EXPECT_EQ(
        dds::encodeData(data, nullptr, sizeof(buffer), written), dds::Result::InvalidArgument);

    data.octetsToInlineQos = 8U;
    EXPECT_EQ(dds::encodeData(data, buffer, sizeof(buffer), written), dds::Result::InvalidArgument);

    dds::DataSubmessage missingPayload;
    missingPayload.payload     = nullptr;
    missingPayload.payloadSize = 1U;
    EXPECT_EQ(
        dds::encodeData(missingPayload, buffer, sizeof(buffer), written),
        dds::Result::InvalidArgument);

    dds::DataSubmessage const valid;
    EXPECT_EQ(dds::encodeData(valid, buffer, 8U, written), dds::Result::BufferTooSmall);
    EXPECT_EQ(written, 0U);

    dds::AckNackSubmessage ackNack;
    ackNack.numBits = dds::MAX_ACKNACK_BITS + 1U;
    EXPECT_EQ(
        dds::encodeAckNack(ackNack, buffer, sizeof(buffer), written), dds::Result::InvalidLength);
}
