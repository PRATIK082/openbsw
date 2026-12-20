/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#pragma once

#include <etl/array.h>

#include <cstddef>
#include <cstdint>

namespace someip
{

/// Result of a codec or registry operation.
enum class Status : std::uint8_t
{
    Ok = 0,
    BufferTooSmall,
    LengthMismatch,
    InvalidMessageType,
    InvalidReturnCode,
    InvalidArgument,
    InvalidEntry,
    InvalidOption,
    InvalidIndex,
    MalformedString,
    CapacityExceeded,
    NotFound,
    AlreadyExists,
};

constexpr bool isOk(Status const status) { return status == Status::Ok; }

/// L4 protocol numbers used by SOME/IP-SD endpoint options.
constexpr std::uint8_t L4_PROTOCOL_UDP = 0x11U;
constexpr std::uint8_t L4_PROTOCOL_TCP = 0x06U;

/// IPv4 transport endpoint (address, L4 protocol and port).
struct Ipv4Endpoint
{
    etl::array<std::uint8_t, 4> address{};
    std::uint8_t l4Protocol = L4_PROTOCOL_UDP;
    std::uint16_t port      = 0U;

    bool operator==(Ipv4Endpoint const& other) const
    {
        return (address == other.address) && (l4Protocol == other.l4Protocol)
               && (port == other.port);
    }

    bool operator!=(Ipv4Endpoint const& other) const { return !(*this == other); }
};

/// IPv6 transport endpoint (address, L4 protocol and port).
struct Ipv6Endpoint
{
    etl::array<std::uint8_t, 16> address{};
    std::uint8_t l4Protocol = L4_PROTOCOL_UDP;
    std::uint16_t port      = 0U;

    bool operator==(Ipv6Endpoint const& other) const
    {
        return (address == other.address) && (l4Protocol == other.l4Protocol)
               && (port == other.port);
    }

    bool operator!=(Ipv6Endpoint const& other) const { return !(*this == other); }
};

} // namespace someip
