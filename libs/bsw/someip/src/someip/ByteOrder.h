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

#include <cstdint>

namespace someip
{
namespace detail
{

/// Big-endian (network byte order) helpers shared by the SOME/IP codecs.
inline void writeU16(std::uint8_t* const buffer, std::uint16_t const value)
{
    buffer[0] = static_cast<std::uint8_t>((value >> 8U) & 0xFFU);
    buffer[1] = static_cast<std::uint8_t>(value & 0xFFU);
}

inline std::uint16_t readU16(std::uint8_t const* const buffer)
{
    return static_cast<std::uint16_t>(
        (static_cast<std::uint16_t>(buffer[0]) << 8U) | static_cast<std::uint16_t>(buffer[1]));
}

inline void writeU24(std::uint8_t* const buffer, std::uint32_t const value)
{
    buffer[0] = static_cast<std::uint8_t>((value >> 16U) & 0xFFU);
    buffer[1] = static_cast<std::uint8_t>((value >> 8U) & 0xFFU);
    buffer[2] = static_cast<std::uint8_t>(value & 0xFFU);
}

inline std::uint32_t readU24(std::uint8_t const* const buffer)
{
    return (static_cast<std::uint32_t>(buffer[0]) << 16U)
           | (static_cast<std::uint32_t>(buffer[1]) << 8U) | static_cast<std::uint32_t>(buffer[2]);
}

inline void writeU32(std::uint8_t* const buffer, std::uint32_t const value)
{
    buffer[0] = static_cast<std::uint8_t>((value >> 24U) & 0xFFU);
    buffer[1] = static_cast<std::uint8_t>((value >> 16U) & 0xFFU);
    buffer[2] = static_cast<std::uint8_t>((value >> 8U) & 0xFFU);
    buffer[3] = static_cast<std::uint8_t>(value & 0xFFU);
}

inline std::uint32_t readU32(std::uint8_t const* const buffer)
{
    return (static_cast<std::uint32_t>(buffer[0]) << 24U)
           | (static_cast<std::uint32_t>(buffer[1]) << 16U)
           | (static_cast<std::uint32_t>(buffer[2]) << 8U) | static_cast<std::uint32_t>(buffer[3]);
}

} // namespace detail
} // namespace someip
