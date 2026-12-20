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

#pragma once

#include <cstddef>
#include <cstdint>

#include <etl/array.h>

namespace dds
{

/// Protocol version of the RTPS wire format.
struct ProtocolVersion
{
    std::uint8_t major = 2U;
    std::uint8_t minor = 3U;
};

inline constexpr bool operator==(ProtocolVersion const& lhs, ProtocolVersion const& rhs)
{
    return (lhs.major == rhs.major) && (lhs.minor == rhs.minor);
}

inline constexpr bool operator!=(ProtocolVersion const& lhs, ProtocolVersion const& rhs)
{
    return !(lhs == rhs);
}

/// Two vendor-specific octets of the RTPS header.
struct VendorId
{
    std::uint8_t major = 0U;
    std::uint8_t minor = 0U;
};

inline constexpr bool operator==(VendorId const& lhs, VendorId const& rhs)
{
    return (lhs.major == rhs.major) && (lhs.minor == rhs.minor);
}

inline constexpr bool operator!=(VendorId const& lhs, VendorId const& rhs) { return !(lhs == rhs); }

/// Protocol version implemented by this codec.
inline constexpr ProtocolVersion PROTOCOL_VERSION{2U, 3U};

/// Placeholder vendor id; users pass the id assigned to their vendor.
inline constexpr VendorId VENDOR_ID_UNKNOWN{0U, 0U};

/// Twelve octets identifying a participant in an RTPS domain.
using GuidPrefix = etl::array<std::uint8_t, 12>;

/// Entity kinds used by the built-in and user-defined endpoints.
enum class EntityKind : std::uint8_t
{
    Unknown            = 0x00U,
    UserWriterNoKey    = 0x03U,
    UserReaderNoKey    = 0x04U,
    BuiltinParticipant = 0xc1U,
    BuiltinWriter      = 0xc2U,
    BuiltinReader      = 0xc7U,
};

/// Four octets identifying an entity inside a participant.
///
/// The first three octets are the entity key, the last one is the entity kind.
struct EntityId
{
    static constexpr std::size_t SIZE = 4U;

    etl::array<std::uint8_t, SIZE> bytes;

    EntityId() : bytes{{0U, 0U, 0U, 0U}} {}

    EntityId(std::uint8_t key0, std::uint8_t key1, std::uint8_t key2, EntityKind kind)
    : bytes{{key0, key1, key2, static_cast<std::uint8_t>(kind)}}
    {}

    /// Build an entity id from a 24-bit key and a kind.
    static EntityId fromKey(std::uint32_t key, EntityKind kind)
    {
        return EntityId(
            static_cast<std::uint8_t>(key >> 16U),
            static_cast<std::uint8_t>(key >> 8U),
            static_cast<std::uint8_t>(key),
            kind);
    }

    /// 24-bit entity key.
    std::uint32_t key() const
    {
        return (static_cast<std::uint32_t>(bytes[0]) << 16U)
               | (static_cast<std::uint32_t>(bytes[1]) << 8U)
               | static_cast<std::uint32_t>(bytes[2]);
    }

    EntityKind kind() const { return static_cast<EntityKind>(bytes[3]); }

    /// Built-in entities have the two most significant kind bits set.
    bool isBuiltin() const { return (bytes[3] & 0xc0U) != 0U; }

    bool operator==(EntityId const& other) const { return bytes == other.bytes; }

    bool operator!=(EntityId const& other) const { return !(*this == other); }
};

/// Well-known entity ids.
namespace entity
{

inline EntityId const UNKNOWN{};
inline EntityId const PARTICIPANT = EntityId::fromKey(0x000001U, EntityKind::BuiltinParticipant);
inline EntityId const SPDP_WRITER = EntityId::fromKey(0x000100U, EntityKind::BuiltinWriter);
inline EntityId const SPDP_READER = EntityId::fromKey(0x000100U, EntityKind::BuiltinReader);

} // namespace entity

/// RTPS sequence number: a signed high part and an unsigned low part.
///
/// This implementation only uses non-negative sequence numbers, for which
/// value() is the exact 64-bit number.
struct SequenceNumber
{
    std::int32_t high = 0;
    std::uint32_t low = 0U;

    std::uint64_t value() const
    {
        return (static_cast<std::uint64_t>(static_cast<std::uint32_t>(high)) << 32U)
               | static_cast<std::uint64_t>(low);
    }

    static SequenceNumber fromValue(std::uint64_t value)
    {
        SequenceNumber sn;
        sn.high = static_cast<std::int32_t>(value >> 32U);
        sn.low  = static_cast<std::uint32_t>(value);
        return sn;
    }

    void increment()
    {
        ++low;
        if (low == 0U)
        {
            ++high;
        }
    }

    void add(std::uint32_t offset) { *this = fromValue(value() + offset); }

    bool operator==(SequenceNumber const& other) const
    {
        return (high == other.high) && (low == other.low);
    }

    bool operator!=(SequenceNumber const& other) const { return !(*this == other); }

    bool operator<(SequenceNumber const& other) const { return value() < other.value(); }

    bool operator<=(SequenceNumber const& other) const { return value() <= other.value(); }

    bool operator>(SequenceNumber const& other) const { return value() > other.value(); }

    bool operator>=(SequenceNumber const& other) const { return value() >= other.value(); }
};

inline SequenceNumber operator+(SequenceNumber const& sn, std::uint32_t offset)
{
    SequenceNumber result = sn;
    result.add(offset);
    return result;
}

/// RTPS timestamp.
struct Time
{
    std::int32_t seconds   = 0;
    std::uint32_t fraction = 0U;
};

inline constexpr bool operator==(Time const& lhs, Time const& rhs)
{
    return (lhs.seconds == rhs.seconds) && (lhs.fraction == rhs.fraction);
}

inline constexpr bool operator!=(Time const& lhs, Time const& rhs) { return !(lhs == rhs); }

/// Globally unique identifier of an entity: participant prefix + entity id.
struct Guid
{
    GuidPrefix prefix{};
    EntityId entityId{};

    bool operator==(Guid const& other) const
    {
        return (prefix == other.prefix) && (entityId == other.entityId);
    }

    bool operator!=(Guid const& other) const { return !(*this == other); }
};

} // namespace dds
