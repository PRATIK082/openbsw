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

#include <bsp/flash/IFlashDriver.h>

#include <cstdint>
#include <vector>

namespace flashtransfer_test
{

/// Minimal in-memory NOR flash double. Erased cells read as 0xFF.
class InMemoryFlashDriver : public ::flash::IFlashDriver
{
public:
    explicit InMemoryFlashDriver(uint32_t size) : _memory(size, ERASED_BYTE) {}

    FlashOperationStatus read(uint32_t source, uint8_t* destination, uint32_t size) override
    {
        if ((destination == nullptr) || ((static_cast<uint64_t>(source) + size) > _memory.size()))
        {
            return FLASH_OP_FAILED;
        }
        for (uint32_t i = 0U; i < size; ++i)
        {
            destination[i] = _memory[source + i];
        }
        return FLASH_OP_SUCCESSFUL;
    }

    FlashOperationStatus write(uint32_t destination, uint8_t const* source, uint32_t size) override
    {
        if ((source == nullptr) || ((static_cast<uint64_t>(destination) + size) > _memory.size()))
        {
            return FLASH_OP_FAILED;
        }
        for (uint32_t i = 0U; i < size; ++i)
        {
            _memory[destination + i] = source[i];
        }
        return FLASH_OP_SUCCESSFUL;
    }

    FlashOperationStatus erase(uint32_t address, uint32_t size) override
    {
        if ((static_cast<uint64_t>(address) + size) > _memory.size())
        {
            return FLASH_OP_FAILED;
        }
        for (uint32_t i = 0U; i < size; ++i)
        {
            _memory[address + i] = ERASED_BYTE;
        }
        return FLASH_OP_SUCCESSFUL;
    }

    FlashOperationStatus flush() override { return FLASH_OP_SUCCESSFUL; }

    FlashOperationStatus
    getBlockSize(uint32_t /* blockStartAddress */, uint32_t& blockSize) override
    {
        blockSize = static_cast<uint32_t>(_memory.size());
        return FLASH_OP_SUCCESSFUL;
    }

    uint8_t at(uint32_t address) const { return _memory[address]; }

    void poke(uint32_t address, uint8_t value) { _memory[address] = value; }

    bool isErased(uint32_t address, uint32_t size) const
    {
        if ((static_cast<uint64_t>(address) + size) > _memory.size())
        {
            return false;
        }
        for (uint32_t i = 0U; i < size; ++i)
        {
            if (_memory[address + i] != ERASED_BYTE)
            {
                return false;
            }
        }
        return true;
    }

private:
    static constexpr uint8_t ERASED_BYTE = 0xFFU;

    std::vector<uint8_t> _memory;
};

} // namespace flashtransfer_test
