/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <updateverify/UpdateManifest.h>

#include <cstring>

namespace updateverify
{

namespace
{

constexpr size_t MAGIC_OFFSET            = 0U;
constexpr size_t VERSION_OFFSET          = 4U;
constexpr size_t TARGET_ID_OFFSET        = 6U;
constexpr size_t IMAGE_LENGTH_OFFSET     = 10U;
constexpr size_t IMAGE_HASH_OFFSET       = 14U;
constexpr size_t COUNTER_OFFSET          = 46U;
constexpr size_t SIGNATURE_LENGTH_OFFSET = 50U;
constexpr size_t SIGNATURE_OFFSET        = 52U;

static_assert(
    SIGNATURE_OFFSET == UpdateManifest::FIXED_SIZE,
    "signature offset must match the fixed manifest size");
static_assert(
    IMAGE_HASH_OFFSET + HASH_SIZE == COUNTER_OFFSET, "manifest field offsets must be contiguous");

void writeU16(uint8_t* output, uint16_t value)
{
    output[0] = static_cast<uint8_t>(value & 0xFFU);
    output[1] = static_cast<uint8_t>((value >> 8U) & 0xFFU);
}

void writeU32(uint8_t* output, uint32_t value)
{
    output[0] = static_cast<uint8_t>(value & 0xFFU);
    output[1] = static_cast<uint8_t>((value >> 8U) & 0xFFU);
    output[2] = static_cast<uint8_t>((value >> 16U) & 0xFFU);
    output[3] = static_cast<uint8_t>((value >> 24U) & 0xFFU);
}

uint16_t readU16(uint8_t const* input)
{
    return static_cast<uint16_t>(
        static_cast<uint16_t>(input[0])
        | static_cast<uint16_t>(static_cast<uint16_t>(input[1]) << 8U));
}

uint32_t readU32(uint8_t const* input)
{
    return static_cast<uint32_t>(input[0]) | (static_cast<uint32_t>(input[1]) << 8U)
           | (static_cast<uint32_t>(input[2]) << 16U) | (static_cast<uint32_t>(input[3]) << 24U);
}

} // namespace

UpdateManifest::ParseStatus UpdateManifest::parse(uint8_t const* data, size_t length)
{
    if ((data == nullptr) || (length < FIXED_SIZE))
    {
        return ParseStatus::Truncated;
    }
    if (readU32(data + MAGIC_OFFSET) != MAGIC)
    {
        return ParseStatus::InvalidMagic;
    }
    if (readU16(data + VERSION_OFFSET) != FORMAT_VERSION)
    {
        return ParseStatus::UnsupportedVersion;
    }
    uint16_t const signatureLength = readU16(data + SIGNATURE_LENGTH_OFFSET);
    if ((signatureLength == 0U) || (signatureLength > MAX_SIGNATURE_SIZE))
    {
        return ParseStatus::InvalidSignatureLength;
    }
    if (length != (FIXED_SIZE + signatureLength))
    {
        return ParseStatus::SizeMismatch;
    }

    UpdateManifest parsed;
    parsed.magic               = MAGIC;
    parsed.formatVersion       = FORMAT_VERSION;
    parsed.targetId            = readU32(data + TARGET_ID_OFFSET);
    parsed.imageLength         = readU32(data + IMAGE_LENGTH_OFFSET);
    parsed.antiRollbackCounter = readU32(data + COUNTER_OFFSET);
    parsed.signatureLength     = signatureLength;
    std::memcpy(parsed.imageHash, data + IMAGE_HASH_OFFSET, HASH_SIZE);
    std::memcpy(parsed.signature, data + SIGNATURE_OFFSET, signatureLength);

    *this = parsed;
    return ParseStatus::Ok;
}

bool UpdateManifest::isSupportedFormat() const
{
    return (magic == MAGIC) && (formatVersion == FORMAT_VERSION) && (signatureLength > 0U)
           && (signatureLength <= MAX_SIGNATURE_SIZE);
}

size_t UpdateManifest::serializedSize() const { return FIXED_SIZE + signatureLength; }

size_t UpdateManifest::serializeSignedRegion(uint8_t* output, size_t capacity) const
{
    if ((output == nullptr) || (capacity < FIXED_SIZE))
    {
        return 0U;
    }
    writeU32(output + MAGIC_OFFSET, magic);
    writeU16(output + VERSION_OFFSET, formatVersion);
    writeU32(output + TARGET_ID_OFFSET, targetId);
    writeU32(output + IMAGE_LENGTH_OFFSET, imageLength);
    std::memcpy(output + IMAGE_HASH_OFFSET, imageHash, HASH_SIZE);
    writeU32(output + COUNTER_OFFSET, antiRollbackCounter);
    writeU16(output + SIGNATURE_LENGTH_OFFSET, signatureLength);
    return FIXED_SIZE;
}

size_t UpdateManifest::serialize(uint8_t* output, size_t capacity) const
{
    if ((output == nullptr) || !isSupportedFormat() || (capacity < serializedSize()))
    {
        return 0U;
    }
    if (serializeSignedRegion(output, capacity) != FIXED_SIZE)
    {
        return 0U;
    }
    std::memcpy(output + SIGNATURE_OFFSET, signature, signatureLength);
    return serializedSize();
}

} // namespace updateverify
