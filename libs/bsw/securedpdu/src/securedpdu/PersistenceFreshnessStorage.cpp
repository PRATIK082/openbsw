/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <securedpdu/PersistenceFreshnessStorage.h>

namespace securedpdu
{
namespace
{
constexpr uint8_t RECORD_FORMAT      = 0x01U;
constexpr uint8_t FORMAT_MASK         = 0x0FU;
constexpr uint8_t RECEIVE_INITIALIZED = 0x10U;

uint32_t readUint32(uint8_t const* data)
{
    return (static_cast<uint32_t>(data[0]) << 24U) | (static_cast<uint32_t>(data[1]) << 16U)
           | (static_cast<uint32_t>(data[2]) << 8U) | static_cast<uint32_t>(data[3]);
}

void writeUint32(uint8_t* data, uint32_t value)
{
    data[0] = static_cast<uint8_t>(value >> 24U);
    data[1] = static_cast<uint8_t>(value >> 16U);
    data[2] = static_cast<uint8_t>(value >> 8U);
    data[3] = static_cast<uint8_t>(value);
}
} // namespace

PersistenceFreshnessStorage::PersistenceFreshnessStorage(
    persistence::Persistence& persistence, uint16_t blockBase)
: _persistence(persistence)
, _blockBase(blockBase)
{}

bool PersistenceFreshnessStorage::blockId(uint32_t pduId, uint16_t& id) const
{
    if (pduId > static_cast<uint32_t>(0xFFFFU - _blockBase))
    {
        return false;
    }
    id = static_cast<uint16_t>(_blockBase + pduId);
    return true;
}

bool PersistenceFreshnessStorage::read(uint32_t pduId, FreshnessRecord& record)
{
    uint16_t id = 0U;
    if (!blockId(pduId, id))
    {
        return false;
    }

    uint8_t buffer[RECORD_SIZE];
    if (_persistence.read(id, buffer, RECORD_SIZE) != persistence::Result::Ok)
    {
        return false;
    }
    if ((buffer[8] & FORMAT_MASK) != RECORD_FORMAT)
    {
        // Never written (default data) or unknown format.
        return false;
    }

    FreshnessRecord decoded;
    decoded.transmitCounter     = readUint32(&buffer[0]);
    decoded.lastAcceptedCounter = readUint32(&buffer[4]);
    decoded.receiveInitialized  = (buffer[8] & RECEIVE_INITIALIZED) != 0U;
    record                      = decoded;
    return true;
}

bool PersistenceFreshnessStorage::write(uint32_t pduId, FreshnessRecord const& record)
{
    uint16_t id = 0U;
    if (!blockId(pduId, id))
    {
        return false;
    }

    uint8_t buffer[RECORD_SIZE];
    writeUint32(&buffer[0], record.transmitCounter);
    writeUint32(&buffer[4], record.lastAcceptedCounter);
    buffer[8] = static_cast<uint8_t>(RECORD_FORMAT
                                    | (record.receiveInitialized ? RECEIVE_INITIALIZED : 0U));
    return _persistence.write(id, buffer, RECORD_SIZE) == persistence::Result::Ok;
}

} // namespace securedpdu
