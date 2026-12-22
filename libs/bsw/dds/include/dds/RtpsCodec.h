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
 * \req SYS-MW-002 RTPS message codec.
 * \trace TEST: RtpsCodecTest (libs/bsw/dds/test)
 */

#pragma once

#include <cstddef>
#include <cstdint>

#include <dds/RtpsTypes.h>
#include <etl/array.h>

namespace dds
{

/// Result of an RTPS encode or decode operation.
enum class Result : std::uint8_t
{
    /// Operation succeeded.
    Ok = 0,
    /// A null buffer or an otherwise unusable argument was passed.
    InvalidArgument,
    /// The caller-provided output buffer is too small.
    BufferTooSmall,
    /// The input ends before the described structure is complete.
    Truncated,
    /// The RTPS magic is missing.
    InvalidMagic,
    /// A submessage uses big-endian encoding, which this codec does not support.
    UnsupportedEndianness,
    /// Length fields are inconsistent with each other or with the buffer.
    InvalidLength,
    /// The submessage id is not one of the supported submessages.
    UnsupportedSubmessage,
};

/// Submessage ids supported by this codec.
enum class SubmessageId : std::uint8_t
{
    AckNack       = 0x06U,
    Heartbeat     = 0x07U,
    InfoTimestamp = 0x09U,
    Data          = 0x15U,
};

/// Bit masks of the submessage flags octet.
namespace flags
{

/// Bit 0: endianness (1 = little endian).
inline constexpr std::uint8_t ENDIANNESS           = 0x01U;
/// INFO_TS bit 1: invalidate the timestamp.
inline constexpr std::uint8_t INVALIDATE_TIMESTAMP = 0x02U;
/// DATA bit 1: inline QoS follows the fixed fields.
inline constexpr std::uint8_t INLINE_QOS           = 0x02U;
/// DATA bit 2: serialized payload present.
inline constexpr std::uint8_t DATA_PRESENT         = 0x04U;
/// DATA bit 3: serialized key present instead of data.
inline constexpr std::uint8_t KEY_PRESENT          = 0x08U;

} // namespace flags

/// Fixed-size RTPS message header (20 octets).
struct RtpsHeader
{
    static constexpr std::size_t SIZE = 20U;

    ProtocolVersion version = PROTOCOL_VERSION;
    VendorId vendorId       = VENDOR_ID_UNKNOWN;
    GuidPrefix guidPrefix{};
};

/// View on one submessage inside a received buffer.
struct SubmessageView
{
    SubmessageId id          = SubmessageId::InfoTimestamp;
    std::uint8_t flags       = 0U;
    std::uint8_t const* body = nullptr;
    std::size_t bodySize     = 0U;
};

/// INFO_TS submessage.
struct InfoTimestamp
{
    Time time;
};

/// DATA submessage.
///
/// The payload points into the buffer that was decoded; it is not copied.
struct DataSubmessage
{
    EntityId readerId{};
    EntityId writerId{};
    SequenceNumber writerSN{};
    std::uint16_t extraFlags        = 0U;
    std::uint16_t octetsToInlineQos = 16U;
    std::uint8_t const* payload     = nullptr;
    std::size_t payloadSize         = 0U;
};

/// HEARTBEAT submessage.
struct HeartbeatSubmessage
{
    EntityId readerId{};
    EntityId writerId{};
    SequenceNumber firstSN{};
    SequenceNumber lastSN{};
    std::int32_t count = 0;
};

/// Number of 32-bit words of the ACKNACK bitmap kept by this implementation.
inline constexpr std::size_t MAX_ACKNACK_WORDS = 8U;

/// Number of ACKNACK bitmap bits kept by this implementation.
inline constexpr std::uint32_t MAX_ACKNACK_BITS = MAX_ACKNACK_WORDS * 32U;

/// ACKNACK submessage.
struct AckNackSubmessage
{
    EntityId readerId{};
    EntityId writerId{};
    SequenceNumber bitmapBase{};
    std::uint32_t numBits = 0U;
    etl::array<std::uint32_t, MAX_ACKNACK_WORDS> bitmap{};
    std::int32_t count = 0;

    /// Whether the bit at \p index is set (a missing sample is requested).
    bool bit(std::uint32_t index) const
    {
        if (index >= numBits)
        {
            return false;
        }
        return ((bitmap[index / 32U] >> (index % 32U)) & 1U) != 0U;
    }

    /// Set the bit at \p index. Does nothing when \p index is outside the bitmap.
    void setBit(std::uint32_t index)
    {
        if (index < numBits)
        {
            bitmap[index / 32U] |= static_cast<std::uint32_t>(1U) << (index % 32U);
        }
    }
};

/// Encode the RTPS header into \p buffer.
///
/// \param[out] written Number of octets written; only set on success.
Result encodeHeader(
    RtpsHeader const& header, std::uint8_t* buffer, std::size_t capacity, std::size_t& written);

/// Decode an RTPS header from \p buffer.
Result decodeHeader(std::uint8_t const* buffer, std::size_t size, RtpsHeader& header);

/// Decode the submessage header at \p buffer and return a view on its body.
///
/// \param[out] consumed Number of octets consumed (header plus body).
Result decodeSubmessage(
    std::uint8_t const* buffer, std::size_t size, SubmessageView& view, std::size_t& consumed);

/// Encode an INFO_TS submessage.
Result encodeInfoTimestamp(
    InfoTimestamp const& timestamp,
    std::uint8_t* buffer,
    std::size_t capacity,
    std::size_t& written);

/// Decode the body of an INFO_TS submessage.
Result decodeInfoTimestamp(SubmessageView const& view, InfoTimestamp& timestamp);

/// Encode a DATA submessage with the serialized payload copied into \p buffer.
///
/// Inline QoS is not generated; \c octetsToInlineQos must be 16.
Result encodeData(
    DataSubmessage const& data, std::uint8_t* buffer, std::size_t capacity, std::size_t& written);

/// Decode the body of a DATA submessage. The payload is left pointing into the
/// decoded buffer.
Result decodeData(SubmessageView const& view, DataSubmessage& data);

/// Encode a HEARTBEAT submessage.
Result encodeHeartbeat(
    HeartbeatSubmessage const& heartbeat,
    std::uint8_t* buffer,
    std::size_t capacity,
    std::size_t& written);

/// Decode the body of a HEARTBEAT submessage.
Result decodeHeartbeat(SubmessageView const& view, HeartbeatSubmessage& heartbeat);

/// Encode an ACKNACK submessage.
Result encodeAckNack(
    AckNackSubmessage const& ackNack,
    std::uint8_t* buffer,
    std::size_t capacity,
    std::size_t& written);

/// Decode the body of an ACKNACK submessage.
Result decodeAckNack(SubmessageView const& view, AckNackSubmessage& ackNack);

} // namespace dds
