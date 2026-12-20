/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <flashtransfer/FlashMetadataStorage.h>

namespace flashtransfer
{

FlashMetadataStorage::FlashMetadataStorage(
    ::flash::IFlashDriver& driver, uint32_t address, uint32_t size)
: _driver(driver), _address(address), _size(size)
{}

FlashMetadataStorage::FlashMetadataStorage(::flash::IFlashDriver& driver, BankLayout const& layout)
: FlashMetadataStorage(driver, layout.metadataAddress, layout.metadataSize)
{}

uint32_t FlashMetadataStorage::getSlotCount() const
{
    return (_size >= (2U * BankMetadata::SERIALIZED_SIZE)) ? 2U : 1U;
}

uint32_t FlashMetadataStorage::getSlotSize() const { return _size / getSlotCount(); }

uint32_t FlashMetadataStorage::getSlotAddress(uint32_t slot) const
{
    return _address + (slot * getSlotSize());
}

bool FlashMetadataStorage::load(BankMetadata& metadata)
{
    if (_size < BankMetadata::SERIALIZED_SIZE)
    {
        return false;
    }

    bool found           = false;
    BankMetadata best    = BankMetadata::createDefault();
    uint32_t const slots = getSlotCount();
    for (uint32_t slot = 0U; slot < slots; ++slot)
    {
        uint8_t record[BankMetadata::SERIALIZED_SIZE] = {0U};
        if (_driver.read(getSlotAddress(slot), record, sizeof(record))
            != ::flash::IFlashDriver::FLASH_OP_SUCCESSFUL)
        {
            continue;
        }
        BankMetadata candidate;
        if (!candidate.deserialize(record, sizeof(record)))
        {
            continue;
        }
        if (!found || (candidate.sequence > best.sequence))
        {
            best  = candidate;
            found = true;
        }
    }

    if (found)
    {
        metadata = best;
    }
    return found;
}

bool FlashMetadataStorage::save(BankMetadata const& metadata)
{
    if (_size < BankMetadata::SERIALIZED_SIZE)
    {
        return false;
    }

    uint32_t const slots = getSlotCount();
    bool found           = false;
    uint32_t newestSlot  = 0U;
    uint32_t newestSeq   = 0U;
    for (uint32_t slot = 0U; slot < slots; ++slot)
    {
        uint8_t record[BankMetadata::SERIALIZED_SIZE] = {0U};
        if (_driver.read(getSlotAddress(slot), record, sizeof(record))
            != ::flash::IFlashDriver::FLASH_OP_SUCCESSFUL)
        {
            continue;
        }
        BankMetadata candidate;
        if (!candidate.deserialize(record, sizeof(record)))
        {
            continue;
        }
        if (!found || (candidate.sequence >= newestSeq))
        {
            newestSlot = slot;
            newestSeq  = candidate.sequence;
            found      = true;
        }
    }

    BankMetadata next = metadata;
    next.sequence     = found ? (newestSeq + 1U) : 1U;
    if (next.sequence == 0U)
    {
        next.sequence = 1U;
    }

    uint32_t const targetSlot  = found ? ((newestSlot + 1U) % slots) : 0U;
    uint32_t const slotAddress = getSlotAddress(targetSlot);
    uint32_t const slotSize    = getSlotSize();
    if (_driver.erase(slotAddress, slotSize) != ::flash::IFlashDriver::FLASH_OP_SUCCESSFUL)
    {
        return false;
    }

    uint8_t record[BankMetadata::SERIALIZED_SIZE] = {0U};
    if (!next.serialize(record, sizeof(record)))
    {
        return false;
    }
    if (_driver.write(slotAddress, record, sizeof(record))
        != ::flash::IFlashDriver::FLASH_OP_SUCCESSFUL)
    {
        return false;
    }
    return _driver.flush() == ::flash::IFlashDriver::FLASH_OP_SUCCESSFUL;
}

bool FlashMetadataStorage::erase()
{
    if (_size == 0U)
    {
        return false;
    }
    return _driver.erase(_address, _size) == ::flash::IFlashDriver::FLASH_OP_SUCCESSFUL;
}

} // namespace flashtransfer
