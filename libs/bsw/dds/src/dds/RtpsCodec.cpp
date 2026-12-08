/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

/**
 * \file
 * \ingroup dds
 */

#include <dds/RtpsCodec.h>

#include <cstring>

namespace dds
{
namespace
{

constexpr std::uint8_t MAGIC[4] = {'R', 'T', 'P', 'S'};

constexpr std::size_t SUBMESSAGE_HEADER_SIZE     = 4U;
constexpr std::size_t INFO_TIMESTAMP_SIZE        = 8U;
constexpr std::size_t DATA_FIXED_SIZE            = 20U;
constexpr std::size_t HEARTBEAT_SIZE             = 28U;
constexpr std::size_t ACKNACK_FIXED_SIZE         = 24U;
constexpr std::size_t MAX_PADDING                = 3U;
constexpr std::uint16_t MIN_OCTETS_TO_INLINE_QOS = 16U;

void writeU16(std::uint8_t* buffer, std::uint16_t value)
{
    buffer[0] = static_cast<std::uint8_t>(value);
    buffer[1] = static_cast<std::uint8_t>(value >> 8U);
}

void writeU32(std::uint8_t* buffer, std::uint32_t value)
{
    buffer[0] = static_cast<std::uint8_t>(value);
    buffer[1] = static_cast<std::uint8_t>(value >> 8U);
    buffer[2] = static_cast<std::uint8_t>(value >> 16U);
    buffer[3] = static_cast<std::uint8_t>(value >> 24U);
}

std::uint16_t readU16(std::uint8_t const* buffer)
{
    return static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(buffer[0])
        | static_cast<std::uint16_t>(static_cast<std::uint16_t>(buffer[1]) << 8U));
}

std::uint32_t readU32(std::uint8_t const* buffer)
{
    return static_cast<std::uint32_t>(buffer[0]) | (static_cast<std::uint32_t>(buffer[1]) << 8U)
           | (static_cast<std::uint32_t>(buffer[2]) << 16U)
           | (static_cast<std::uint32_t>(buffer[3]) << 24U);
}

void writeEntityId(std::uint8_t* buffer, EntityId const& entityId)
{
    for (std::size_t i = 0U; i < EntityId::SIZE; ++i)
    {
        buffer[i] = entityId.bytes[i];
    }
}

EntityId readEntityId(std::uint8_t const* buffer)
{
    return EntityId(buffer[0], buffer[1], buffer[2], static_cast<EntityKind>(buffer[3]));
}

void writeSequenceNumber(std::uint8_t* buffer, SequenceNumber const& sn)
{
    writeU32(buffer, static_cast<std::uint32_t>(sn.high));
    writeU32(buffer + 4U, sn.low);
}

SequenceNumber readSequenceNumber(std::uint8_t const* buffer)
{
    SequenceNumber sn;
    sn.high = static_cast<std::int32_t>(readU32(buffer));
    sn.low  = readU32(buffer + 4U);
    return sn;
}

void writeSubmessageHeader(
    std::uint8_t* buffer, SubmessageId id, std::uint8_t flags, std::uint16_t octetsToNextHeader)
{
    buffer[0] = static_cast<std::uint8_t>(id);
    buffer[1] = flags;
    writeU16(buffer + 2U, octetsToNextHeader);
}

} // namespace

Result encodeHeader(
    RtpsHeader const& header, std::uint8_t* buffer, std::size_t capacity, std::size_t& written)
{
    written = 0U;
    if (buffer == nullptr)
    {
        return Result::InvalidArgument;
    }
    if (capacity < RtpsHeader::SIZE)
    {
        return Result::BufferTooSmall;
    }

    for (std::size_t i = 0U; i < sizeof(MAGIC); ++i)
    {
        buffer[i] = MAGIC[i];
    }
    buffer[4] = header.version.major;
    buffer[5] = header.version.minor;
    buffer[6] = header.vendorId.major;
    buffer[7] = header.vendorId.minor;
    for (std::size_t i = 0U; i < header.guidPrefix.size(); ++i)
    {
        buffer[8U + i] = header.guidPrefix[i];
    }

    written = RtpsHeader::SIZE;
    return Result::Ok;
}

Result decodeHeader(std::uint8_t const* buffer, std::size_t size, RtpsHeader& header)
{
    if (buffer == nullptr)
    {
        return Result::InvalidArgument;
    }
    if (size < RtpsHeader::SIZE)
    {
        return Result::Truncated;
    }
    if (std::memcmp(buffer, MAGIC, sizeof(MAGIC)) != 0)
    {
        return Result::InvalidMagic;
    }

    header.version.major  = buffer[4];
    header.version.minor  = buffer[5];
    header.vendorId.major = buffer[6];
    header.vendorId.minor = buffer[7];
    for (std::size_t i = 0U; i < header.guidPrefix.size(); ++i)
    {
        header.guidPrefix[i] = buffer[8U + i];
    }

    return Result::Ok;
}

Result decodeSubmessage(
    std::uint8_t const* buffer, std::size_t size, SubmessageView& view, std::size_t& consumed)
{
    consumed = 0U;
    if (buffer == nullptr)
    {
        return Result::InvalidArgument;
    }
    if (size < SUBMESSAGE_HEADER_SIZE)
    {
        return Result::Truncated;
    }

    SubmessageId const id = static_cast<SubmessageId>(buffer[0]);
    switch (id)
    {
        case SubmessageId::AckNack:
        case SubmessageId::Heartbeat:
        case SubmessageId::InfoTimestamp:
        case SubmessageId::Data:          break;
        default:                          return Result::UnsupportedSubmessage;
    }

    std::uint8_t const submessageFlags = buffer[1];
    if ((submessageFlags & flags::ENDIANNESS) == 0U)
    {
        return Result::UnsupportedEndianness;
    }

    std::uint16_t const octetsToNextHeader = readU16(buffer + 2U);
    std::size_t bodySize                   = 0U;
    if (octetsToNextHeader == 0U)
    {
        // A zero length means the submessage extends to the end of the buffer.
        bodySize = size - SUBMESSAGE_HEADER_SIZE;
    }
    else
    {
        if (static_cast<std::size_t>(octetsToNextHeader) > (size - SUBMESSAGE_HEADER_SIZE))
        {
            return Result::Truncated;
        }
        bodySize = octetsToNextHeader;
    }

    view.id       = id;
    view.flags    = submessageFlags;
    view.body     = buffer + SUBMESSAGE_HEADER_SIZE;
    view.bodySize = bodySize;
    consumed      = SUBMESSAGE_HEADER_SIZE + bodySize;
    return Result::Ok;
}

Result encodeInfoTimestamp(
    InfoTimestamp const& timestamp,
    std::uint8_t* buffer,
    std::size_t capacity,
    std::size_t& written)
{
    written = 0U;
    if (buffer == nullptr)
    {
        return Result::InvalidArgument;
    }
    if (capacity < (SUBMESSAGE_HEADER_SIZE + INFO_TIMESTAMP_SIZE))
    {
        return Result::BufferTooSmall;
    }

    writeSubmessageHeader(
        buffer,
        SubmessageId::InfoTimestamp,
        flags::ENDIANNESS,
        static_cast<std::uint16_t>(INFO_TIMESTAMP_SIZE));
    writeU32(buffer + 4U, static_cast<std::uint32_t>(timestamp.time.seconds));
    writeU32(buffer + 8U, timestamp.time.fraction);

    written = SUBMESSAGE_HEADER_SIZE + INFO_TIMESTAMP_SIZE;
    return Result::Ok;
}

Result decodeInfoTimestamp(SubmessageView const& view, InfoTimestamp& timestamp)
{
    if (view.id != SubmessageId::InfoTimestamp)
    {
        return Result::UnsupportedSubmessage;
    }
    if ((view.flags & flags::ENDIANNESS) == 0U)
    {
        return Result::UnsupportedEndianness;
    }
    if ((view.flags & flags::INVALIDATE_TIMESTAMP) != 0U)
    {
        timestamp.time = Time{};
        return Result::Ok;
    }
    if (view.bodySize < INFO_TIMESTAMP_SIZE)
    {
        return Result::Truncated;
    }
    if (view.bodySize > (INFO_TIMESTAMP_SIZE + MAX_PADDING))
    {
        return Result::InvalidLength;
    }

    timestamp.time.seconds  = static_cast<std::int32_t>(readU32(view.body));
    timestamp.time.fraction = readU32(view.body + 4U);
    return Result::Ok;
}

Result encodeData(
    DataSubmessage const& data, std::uint8_t* buffer, std::size_t capacity, std::size_t& written)
{
    written = 0U;
    if (buffer == nullptr)
    {
        return Result::InvalidArgument;
    }
    if ((data.payloadSize != 0U) && (data.payload == nullptr))
    {
        return Result::InvalidArgument;
    }
    if (data.octetsToInlineQos != MIN_OCTETS_TO_INLINE_QOS)
    {
        // Inline QoS is not generated by this codec.
        return Result::InvalidArgument;
    }

    std::size_t const bodySize = DATA_FIXED_SIZE + data.payloadSize;
    if (bodySize > 0xffffU)
    {
        return Result::InvalidLength;
    }
    if (capacity < (SUBMESSAGE_HEADER_SIZE + bodySize))
    {
        return Result::BufferTooSmall;
    }

    writeSubmessageHeader(
        buffer,
        SubmessageId::Data,
        static_cast<std::uint8_t>(flags::ENDIANNESS | flags::DATA_PRESENT),
        static_cast<std::uint16_t>(bodySize));
    writeU16(buffer + 4U, data.extraFlags);
    writeU16(buffer + 6U, data.octetsToInlineQos);
    writeEntityId(buffer + 8U, data.readerId);
    writeEntityId(buffer + 12U, data.writerId);
    writeSequenceNumber(buffer + 16U, data.writerSN);
    if (data.payloadSize != 0U)
    {
        std::memcpy(buffer + 24U, data.payload, data.payloadSize);
    }

    written = SUBMESSAGE_HEADER_SIZE + bodySize;
    return Result::Ok;
}

Result decodeData(SubmessageView const& view, DataSubmessage& data)
{
    if (view.id != SubmessageId::Data)
    {
        return Result::UnsupportedSubmessage;
    }
    if ((view.flags & flags::ENDIANNESS) == 0U)
    {
        return Result::UnsupportedEndianness;
    }
    if (view.bodySize < DATA_FIXED_SIZE)
    {
        return Result::Truncated;
    }

    std::uint16_t const octetsToInlineQos = readU16(view.body + 2U);
    if (octetsToInlineQos < MIN_OCTETS_TO_INLINE_QOS)
    {
        return Result::InvalidLength;
    }
    std::size_t const inlineQosOffset = 4U + static_cast<std::size_t>(octetsToInlineQos);
    if (inlineQosOffset > view.bodySize)
    {
        return Result::InvalidLength;
    }

    data.extraFlags        = readU16(view.body);
    data.octetsToInlineQos = octetsToInlineQos;
    data.readerId          = readEntityId(view.body + 4U);
    data.writerId          = readEntityId(view.body + 8U);
    data.writerSN          = readSequenceNumber(view.body + 12U);
    data.payload           = view.body + inlineQosOffset;
    data.payloadSize       = view.bodySize - inlineQosOffset;
    return Result::Ok;
}

Result encodeHeartbeat(
    HeartbeatSubmessage const& heartbeat,
    std::uint8_t* buffer,
    std::size_t capacity,
    std::size_t& written)
{
    written = 0U;
    if (buffer == nullptr)
    {
        return Result::InvalidArgument;
    }
    if (capacity < (SUBMESSAGE_HEADER_SIZE + HEARTBEAT_SIZE))
    {
        return Result::BufferTooSmall;
    }

    writeSubmessageHeader(
        buffer,
        SubmessageId::Heartbeat,
        flags::ENDIANNESS,
        static_cast<std::uint16_t>(HEARTBEAT_SIZE));
    writeEntityId(buffer + 4U, heartbeat.readerId);
    writeEntityId(buffer + 8U, heartbeat.writerId);
    writeSequenceNumber(buffer + 12U, heartbeat.firstSN);
    writeSequenceNumber(buffer + 20U, heartbeat.lastSN);
    writeU32(buffer + 28U, static_cast<std::uint32_t>(heartbeat.count));

    written = SUBMESSAGE_HEADER_SIZE + HEARTBEAT_SIZE;
    return Result::Ok;
}

Result decodeHeartbeat(SubmessageView const& view, HeartbeatSubmessage& heartbeat)
{
    if (view.id != SubmessageId::Heartbeat)
    {
        return Result::UnsupportedSubmessage;
    }
    if ((view.flags & flags::ENDIANNESS) == 0U)
    {
        return Result::UnsupportedEndianness;
    }
    if (view.bodySize < HEARTBEAT_SIZE)
    {
        return Result::Truncated;
    }
    if (view.bodySize > (HEARTBEAT_SIZE + MAX_PADDING))
    {
        return Result::InvalidLength;
    }

    heartbeat.readerId = readEntityId(view.body);
    heartbeat.writerId = readEntityId(view.body + 4U);
    heartbeat.firstSN  = readSequenceNumber(view.body + 8U);
    heartbeat.lastSN   = readSequenceNumber(view.body + 16U);
    heartbeat.count    = static_cast<std::int32_t>(readU32(view.body + 24U));
    return Result::Ok;
}

Result encodeAckNack(
    AckNackSubmessage const& ackNack,
    std::uint8_t* buffer,
    std::size_t capacity,
    std::size_t& written)
{
    written = 0U;
    if (buffer == nullptr)
    {
        return Result::InvalidArgument;
    }
    if (ackNack.numBits > MAX_ACKNACK_BITS)
    {
        return Result::InvalidLength;
    }

    std::uint32_t const words  = (ackNack.numBits + 31U) / 32U;
    std::size_t const bodySize = ACKNACK_FIXED_SIZE + (words * 4U);
    if (capacity < (SUBMESSAGE_HEADER_SIZE + bodySize))
    {
        return Result::BufferTooSmall;
    }

    writeSubmessageHeader(
        buffer, SubmessageId::AckNack, flags::ENDIANNESS, static_cast<std::uint16_t>(bodySize));
    writeEntityId(buffer + 4U, ackNack.readerId);
    writeEntityId(buffer + 8U, ackNack.writerId);
    writeSequenceNumber(buffer + 12U, ackNack.bitmapBase);
    writeU32(buffer + 20U, ackNack.numBits);
    for (std::uint32_t word = 0U; word < words; ++word)
    {
        writeU32(buffer + 24U + (word * 4U), ackNack.bitmap[word]);
    }
    writeU32(buffer + 24U + (words * 4U), static_cast<std::uint32_t>(ackNack.count));

    written = SUBMESSAGE_HEADER_SIZE + bodySize;
    return Result::Ok;
}

Result decodeAckNack(SubmessageView const& view, AckNackSubmessage& ackNack)
{
    if (view.id != SubmessageId::AckNack)
    {
        return Result::UnsupportedSubmessage;
    }
    if ((view.flags & flags::ENDIANNESS) == 0U)
    {
        return Result::UnsupportedEndianness;
    }
    if (view.bodySize < ACKNACK_FIXED_SIZE)
    {
        return Result::Truncated;
    }

    std::uint32_t const numBits = readU32(view.body + 16U);
    if (numBits > MAX_ACKNACK_BITS)
    {
        return Result::InvalidLength;
    }
    std::uint32_t const words          = (numBits + 31U) / 32U;
    std::size_t const expectedBodySize = ACKNACK_FIXED_SIZE + (words * 4U);
    if (view.bodySize < expectedBodySize)
    {
        return Result::Truncated;
    }
    if (view.bodySize > (expectedBodySize + MAX_PADDING))
    {
        return Result::InvalidLength;
    }

    ackNack.readerId   = readEntityId(view.body);
    ackNack.writerId   = readEntityId(view.body + 4U);
    ackNack.bitmapBase = readSequenceNumber(view.body + 8U);
    ackNack.numBits    = numBits;
    ackNack.bitmap     = {};
    for (std::uint32_t word = 0U; word < words; ++word)
    {
        ackNack.bitmap[word] = readU32(view.body + 20U + (word * 4U));
    }
    ackNack.count = static_cast<std::int32_t>(readU32(view.body + 20U + (words * 4U)));
    return Result::Ok;
}

} // namespace dds
