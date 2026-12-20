/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <keym/PersistenceKeyStorage.h>

namespace keym
{
namespace
{
constexpr uint16_t HEADER_SIZE = 10U;
constexpr uint16_t CRC_SIZE    = 4U;

uint16_t readUint16(uint8_t const* data)
{
    return static_cast<uint16_t>((static_cast<uint16_t>(data[0]) << 8U) | data[1]);
}
} // namespace

bool PersistenceKeyStorage::read(uint16_t id, uint8_t* data, uint16_t capacity, uint16_t& length)
{
    length = 0U;
    if (data == nullptr)
    {
        return false;
    }

    uint8_t header[HEADER_SIZE];
    if (_persistence.read(blockId(id), header, sizeof(header)) != persistence::Result::Ok)
    {
        return false;
    }

    uint16_t const keyLength = readUint16(&header[8]);
    uint16_t const total
        = static_cast<uint16_t>(HEADER_SIZE + keyLength + CRC_SIZE);
    if ((keyLength == 0U) || (capacity < total))
    {
        return false;
    }

    if (_persistence.read(blockId(id), data, total) != persistence::Result::Ok)
    {
        return false;
    }
    length = total;
    return true;
}

bool PersistenceKeyStorage::write(uint16_t id, uint8_t const* data, uint16_t length)
{
    if ((data == nullptr) || (length == 0U))
    {
        return false;
    }
    return _persistence.write(blockId(id), data, length) == persistence::Result::Ok;
}

bool PersistenceKeyStorage::erase(uint16_t id)
{
    return _persistence.setToDefault(blockId(id)) == persistence::Result::Ok;
}

} // namespace keym
