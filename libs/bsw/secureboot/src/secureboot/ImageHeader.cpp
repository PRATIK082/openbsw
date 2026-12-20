/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <secureboot/ImageHeader.h>

namespace secureboot
{

namespace
{

std::uint16_t readU16(etl::span<std::uint8_t const> buffer, std::size_t offset)
{
    return static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(buffer[offset])
        | (static_cast<std::uint16_t>(buffer[offset + 1U]) << 8U));
}

std::uint32_t readU32(etl::span<std::uint8_t const> buffer, std::size_t offset)
{
    return static_cast<std::uint32_t>(buffer[offset])
           | (static_cast<std::uint32_t>(buffer[offset + 1U]) << 8U)
           | (static_cast<std::uint32_t>(buffer[offset + 2U]) << 16U)
           | (static_cast<std::uint32_t>(buffer[offset + 3U]) << 24U);
}

} // namespace

HeaderResult ImageHeader::parse(
    etl::span<std::uint8_t const> buffer,
    std::size_t maxImageLength,
    ImageHeader& header,
    etl::span<std::uint8_t const>& payload)
{
    if (buffer.size() < SERIALIZED_SIZE)
    {
        return HeaderResult::InvalidHeader;
    }

    ImageHeader parsed;
    parsed.magic = readU32(buffer, 0U);
    if (parsed.magic != MAGIC)
    {
        return HeaderResult::InvalidHeader;
    }

    parsed.version = readU16(buffer, 4U);
    if (parsed.version != FORMAT_VERSION)
    {
        return HeaderResult::InvalidHeader;
    }

    if ((readU16(buffer, 6U) != 0U) || (readU16(buffer, 50U) != 0U))
    {
        return HeaderResult::InvalidHeader;
    }

    parsed.imageLength         = readU32(buffer, 8U);
    parsed.antiRollbackCounter = readU32(buffer, 12U);
    for (std::size_t i = 0U; i < HASH_LENGTH; ++i)
    {
        parsed.imageHash[i] = buffer[16U + i];
    }

    std::size_t const signatureLength = readU16(buffer, 48U);
    if ((signatureLength == 0U) || (signatureLength > MAX_SIGNATURE_LENGTH)
        || (parsed.imageLength == 0U))
    {
        return HeaderResult::InvalidHeader;
    }

    if (parsed.imageLength > maxImageLength)
    {
        return HeaderResult::ImageTooLarge;
    }

    if (signatureLength > (buffer.size() - SERIALIZED_SIZE))
    {
        return HeaderResult::ImageTooLarge;
    }

    std::size_t const payloadOffset = SERIALIZED_SIZE + signatureLength;
    if (parsed.imageLength > (buffer.size() - payloadOffset))
    {
        return HeaderResult::ImageTooLarge;
    }

    if ((payloadOffset + parsed.imageLength) != buffer.size())
    {
        return HeaderResult::InvalidHeader;
    }

    parsed.signature = buffer.subspan(SERIALIZED_SIZE, signatureLength);
    payload          = buffer.subspan(payloadOffset, parsed.imageLength);
    header           = parsed;
    return HeaderResult::Ok;
}

} // namespace secureboot
