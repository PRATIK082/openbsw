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

#include "ByteOrder.h"

#include <cstring>

namespace someip
{

PayloadWriter::PayloadWriter(std::uint8_t* buffer, std::size_t capacity)
: buffer_(buffer), capacity_((buffer != nullptr) ? capacity : 0U)
{}

Status PayloadWriter::writeU8(std::uint8_t const value)
{
    if (remaining() < 1U)
    {
        return Status::BufferTooSmall;
    }
    buffer_[position_] = value;
    ++position_;
    return Status::Ok;
}

Status PayloadWriter::writeU16(std::uint16_t const value)
{
    if (remaining() < 2U)
    {
        return Status::BufferTooSmall;
    }
    detail::writeU16(&buffer_[position_], value);
    position_ += 2U;
    return Status::Ok;
}

Status PayloadWriter::writeU32(std::uint32_t const value)
{
    if (remaining() < 4U)
    {
        return Status::BufferTooSmall;
    }
    detail::writeU32(&buffer_[position_], value);
    position_ += 4U;
    return Status::Ok;
}

Status PayloadWriter::writeF32(float const value)
{
    std::uint32_t bits = 0U;
    static_assert(sizeof(bits) == sizeof(value), "float must be 32 bit");
    std::memcpy(&bits, &value, sizeof(bits));
    return writeU32(bits);
}

Status PayloadWriter::writeBytes(std::uint8_t const* data, std::size_t const length)
{
    if (length == 0U)
    {
        return Status::Ok;
    }
    if (data == nullptr)
    {
        return Status::InvalidArgument;
    }
    if (remaining() < length)
    {
        return Status::BufferTooSmall;
    }
    std::memcpy(&buffer_[position_], data, length);
    position_ += length;
    return Status::Ok;
}

Status PayloadWriter::writeString(etl::string_view const text, std::uint8_t const padding)
{
    if (text.size() > 0xFFFFFFFFU)
    {
        return Status::InvalidArgument;
    }
    std::size_t const pad = paddingFor(text.size());
    if (remaining() < (4U + text.size() + pad))
    {
        return Status::BufferTooSmall;
    }

    Status status = writeU32(static_cast<std::uint32_t>(text.size()));
    if (isOk(status))
    {
        status = writeBytes(reinterpret_cast<std::uint8_t const*>(text.data()), text.size());
    }
    for (std::size_t i = 0U; isOk(status) && (i < pad); ++i)
    {
        status = writeU8(padding);
    }
    return status;
}

PayloadReader::PayloadReader(std::uint8_t const* data, std::size_t size)
: data_(data), size_((data != nullptr) ? size : 0U)
{}

Status PayloadReader::readU8(std::uint8_t& value)
{
    if (remaining() < 1U)
    {
        return Status::BufferTooSmall;
    }
    value = data_[position_];
    ++position_;
    return Status::Ok;
}

Status PayloadReader::readU16(std::uint16_t& value)
{
    if (remaining() < 2U)
    {
        return Status::BufferTooSmall;
    }
    value = detail::readU16(&data_[position_]);
    position_ += 2U;
    return Status::Ok;
}

Status PayloadReader::readU32(std::uint32_t& value)
{
    if (remaining() < 4U)
    {
        return Status::BufferTooSmall;
    }
    value = detail::readU32(&data_[position_]);
    position_ += 4U;
    return Status::Ok;
}

Status PayloadReader::readF32(float& value)
{
    std::uint32_t bits  = 0U;
    Status const status = readU32(bits);
    if (!isOk(status))
    {
        return status;
    }
    std::memcpy(&value, &bits, sizeof(value));
    return Status::Ok;
}

Status PayloadReader::readBytes(std::uint8_t* output, std::size_t const length)
{
    if (length == 0U)
    {
        return Status::Ok;
    }
    if (output == nullptr)
    {
        return Status::InvalidArgument;
    }
    if (remaining() < length)
    {
        return Status::BufferTooSmall;
    }
    std::memcpy(output, &data_[position_], length);
    position_ += length;
    return Status::Ok;
}

Status PayloadReader::readString(etl::string_view& text)
{
    std::size_t const start = position_;
    std::uint32_t length    = 0U;
    Status status           = readU32(length);
    if (!isOk(status))
    {
        return status;
    }

    std::size_t const pad = PayloadWriter::paddingFor(length);
    if ((remaining() < length) || (remaining() - length < pad))
    {
        position_ = start;
        return Status::BufferTooSmall;
    }

    text = etl::string_view(reinterpret_cast<char const*>(&data_[position_]), length);
    position_ += length + pad;
    return Status::Ok;
}

Status PayloadReader::readString(etl::istring& text)
{
    etl::string_view view;
    Status const status = readString(view);
    if (!isOk(status))
    {
        return status;
    }
    if (text.capacity() < view.size())
    {
        return Status::BufferTooSmall;
    }
    text.assign(view.data(), view.size());
    return Status::Ok;
}

} // namespace someip
