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

#include "someip/Types.h"

#include <etl/array.h>
#include <etl/string.h>
#include <etl/string_view.h>

#include <cstddef>
#include <cstdint>

namespace someip
{

/// Serializes primitive values into a bounded buffer using big-endian byte order.
/// Every write is bounds checked and leaves the writer untouched on failure.
class PayloadWriter
{
public:
    PayloadWriter(std::uint8_t* buffer, std::size_t capacity);

    Status writeU8(std::uint8_t value);
    Status writeU16(std::uint16_t value);
    Status writeU32(std::uint32_t value);
    Status writeF32(float value);
    Status writeBytes(std::uint8_t const* data, std::size_t length);

    template<std::size_t N>
    Status writeArray(etl::array<std::uint8_t, N> const& value)
    {
        return writeBytes(value.data(), N);
    }

    /// Writes a length-prefixed string and pads it to a 4-byte boundary.
    /// The length prefix contains the text length without the padding.
    Status writeString(etl::string_view text, std::uint8_t padding = 0U);

    /// Number of bytes needed to pad \p length to a 4-byte boundary.
    static constexpr std::size_t paddingFor(std::size_t const length)
    {
        return (4U - (length % 4U)) % 4U;
    }

    std::size_t size() const { return position_; }

    std::size_t remaining() const { return capacity_ - position_; }

    void reset() { position_ = 0U; }

private:
    std::uint8_t* buffer_;
    std::size_t capacity_;
    std::size_t position_ = 0U;
};

/// Deserializes primitive values from a bounded buffer using big-endian byte order.
/// Every read is bounds checked and leaves the reader untouched on failure.
class PayloadReader
{
public:
    PayloadReader(std::uint8_t const* data, std::size_t size);

    Status readU8(std::uint8_t& value);
    Status readU16(std::uint16_t& value);
    Status readU32(std::uint32_t& value);
    Status readF32(float& value);
    Status readBytes(std::uint8_t* output, std::size_t length);

    template<std::size_t N>
    Status readArray(etl::array<std::uint8_t, N>& value)
    {
        return readBytes(value.data(), N);
    }

    /// Reads a length-prefixed, padded string as a view into the input buffer.
    Status readString(etl::string_view& text);

    /// Reads a length-prefixed, padded string into \p text.
    /// Returns BufferTooSmall when \p text cannot hold the value.
    Status readString(etl::istring& text);

    std::size_t position() const { return position_; }

    std::size_t remaining() const { return size_ - position_; }

    bool atEnd() const { return position_ == size_; }

private:
    std::uint8_t const* data_;
    std::size_t size_;
    std::size_t position_ = 0U;
};

} // namespace someip
