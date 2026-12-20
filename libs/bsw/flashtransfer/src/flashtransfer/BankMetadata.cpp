/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <flashtransfer/BankMetadata.h>

#include <persistence/Crc.h>

namespace flashtransfer
{

namespace
{

constexpr size_t MAGIC_OFFSET         = 0U;
constexpr size_t VERSION_OFFSET       = 4U;
constexpr size_t STATE_OFFSET         = 6U;
constexpr size_t ACTIVE_OFFSET        = 7U;
constexpr size_t PENDING_OFFSET       = 8U;
constexpr size_t PREVIOUS_OFFSET      = 9U;
constexpr size_t SEQUENCE_OFFSET      = 10U;
constexpr size_t IMAGE_VERSION_OFFSET = 14U;
constexpr size_t IMAGE_SIZE_OFFSET    = 18U;
constexpr size_t IMAGE_CRC_OFFSET     = 22U;
constexpr size_t METADATA_CRC_OFFSET  = 26U;

void writeU16(uint8_t* buffer, uint16_t value)
{
    buffer[0] = static_cast<uint8_t>(value & 0xFFU);
    buffer[1] = static_cast<uint8_t>((value >> 8U) & 0xFFU);
}

uint16_t readU16(uint8_t const* buffer)
{
    return static_cast<uint16_t>(
        static_cast<uint16_t>(buffer[0]) | (static_cast<uint16_t>(buffer[1]) << 8U));
}

void writeU32(uint8_t* buffer, uint32_t value)
{
    buffer[0] = static_cast<uint8_t>(value & 0xFFU);
    buffer[1] = static_cast<uint8_t>((value >> 8U) & 0xFFU);
    buffer[2] = static_cast<uint8_t>((value >> 16U) & 0xFFU);
    buffer[3] = static_cast<uint8_t>((value >> 24U) & 0xFFU);
}

uint32_t readU32(uint8_t const* buffer)
{
    return static_cast<uint32_t>(buffer[0]) | (static_cast<uint32_t>(buffer[1]) << 8U)
           | (static_cast<uint32_t>(buffer[2]) << 16U) | (static_cast<uint32_t>(buffer[3]) << 24U);
}

} // namespace

BankMetadata BankMetadata::createDefault() { return BankMetadata{}; }

bool BankMetadata::isValid() const
{
    if (!isBank(activeBank))
    {
        return false;
    }
    if (static_cast<uint8_t>(state) > static_cast<uint8_t>(State::Rollback))
    {
        return false;
    }
    if ((state == State::Pending) && (!isBank(pendingBank) || (pendingBank == activeBank)))
    {
        return false;
    }
    if ((state == State::Validated) && (!isBank(previousBank) || (previousBank == activeBank)))
    {
        return false;
    }
    return true;
}

bool BankMetadata::serialize(uint8_t* buffer, size_t bufferSize) const
{
    if ((buffer == nullptr) || (bufferSize < SERIALIZED_SIZE) || !isValid())
    {
        return false;
    }

    for (size_t i = 0U; i < SERIALIZED_SIZE; ++i)
    {
        buffer[i] = 0U;
    }
    writeU32(&buffer[MAGIC_OFFSET], MAGIC);
    writeU16(&buffer[VERSION_OFFSET], FORMAT_VERSION);
    buffer[STATE_OFFSET]    = static_cast<uint8_t>(state);
    buffer[ACTIVE_OFFSET]   = static_cast<uint8_t>(activeBank);
    buffer[PENDING_OFFSET]  = static_cast<uint8_t>(pendingBank);
    buffer[PREVIOUS_OFFSET] = static_cast<uint8_t>(previousBank);
    writeU32(&buffer[SEQUENCE_OFFSET], sequence);
    writeU32(&buffer[IMAGE_VERSION_OFFSET], imageVersion);
    writeU32(&buffer[IMAGE_SIZE_OFFSET], imageSize);
    writeU32(&buffer[IMAGE_CRC_OFFSET], imageCrc);
    writeU32(&buffer[METADATA_CRC_OFFSET], persistence::crc32Ieee(buffer, METADATA_CRC_OFFSET));
    return true;
}

bool BankMetadata::deserialize(uint8_t const* buffer, size_t bufferSize)
{
    if ((buffer == nullptr) || (bufferSize < SERIALIZED_SIZE))
    {
        return false;
    }
    if (readU32(&buffer[MAGIC_OFFSET]) != MAGIC)
    {
        return false;
    }
    if (readU16(&buffer[VERSION_OFFSET]) != FORMAT_VERSION)
    {
        return false;
    }
    if (readU32(&buffer[METADATA_CRC_OFFSET])
        != persistence::crc32Ieee(buffer, METADATA_CRC_OFFSET))
    {
        return false;
    }

    state        = static_cast<State>(buffer[STATE_OFFSET]);
    activeBank   = static_cast<Bank>(buffer[ACTIVE_OFFSET]);
    pendingBank  = static_cast<Bank>(buffer[PENDING_OFFSET]);
    previousBank = static_cast<Bank>(buffer[PREVIOUS_OFFSET]);
    sequence     = readU32(&buffer[SEQUENCE_OFFSET]);
    imageVersion = readU32(&buffer[IMAGE_VERSION_OFFSET]);
    imageSize    = readU32(&buffer[IMAGE_SIZE_OFFSET]);
    imageCrc     = readU32(&buffer[IMAGE_CRC_OFFSET]);
    return isValid();
}

} // namespace flashtransfer
