/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include "flash/PosixFlashDriver.h"

#include "flash/FlashConfiguration.h"

#include <algorithm>

namespace flash
{

PosixFlashDriver::PosixFlashDriver() : PosixFlashDriver(POSIX_FLASH_SIZE) {}

PosixFlashDriver::PosixFlashDriver(uint32_t size)
: _memory((size == 0U) ? POSIX_FLASH_SIZE : size, 0xFFU)
{}

void PosixFlashDriver::init() { std::fill(_memory.begin(), _memory.end(), 0xFFU); }

bool PosixFlashDriver::isRangeValid(uint32_t address, uint32_t size) const
{
    uint32_t const total = static_cast<uint32_t>(_memory.size());
    return (address <= total) && (size <= (total - address));
}

IFlashDriver::FlashOperationStatus PosixFlashDriver::read(
    uint32_t source, uint8_t* destination, uint32_t size)
{
    if ((destination == nullptr) || !isRangeValid(source, size))
    {
        return FLASH_OP_FAILED;
    }
    std::copy(_memory.begin() + source, _memory.begin() + source + size, destination);
    return FLASH_OP_SUCCESSFUL;
}

IFlashDriver::FlashOperationStatus PosixFlashDriver::write(
    uint32_t destination, uint8_t const* source, uint32_t size)
{
    if ((source == nullptr) || !isRangeValid(destination, size))
    {
        return FLASH_OP_FAILED;
    }
    std::copy(source, source + size, _memory.begin() + destination);
    return FLASH_OP_SUCCESSFUL;
}

IFlashDriver::FlashOperationStatus PosixFlashDriver::erase(uint32_t address, uint32_t size)
{
    if (!isRangeValid(address, size))
    {
        return FLASH_OP_FAILED;
    }
    std::fill(_memory.begin() + address, _memory.begin() + address + size, 0xFFU);
    return FLASH_OP_SUCCESSFUL;
}

IFlashDriver::FlashOperationStatus PosixFlashDriver::flush() { return FLASH_OP_SUCCESSFUL; }

IFlashDriver::FlashOperationStatus PosixFlashDriver::getBlockSize(
    uint32_t blockStartAddress, uint32_t& blockSize)
{
    blockSize = 0U;
    if (((blockStartAddress % POSIX_FLASH_BLOCK_SIZE) != 0U)
        || (blockStartAddress >= _memory.size()))
    {
        return FLASH_OP_FAILED;
    }
    blockSize = POSIX_FLASH_BLOCK_SIZE;
    return FLASH_OP_SUCCESSFUL;
}

} // namespace flash
