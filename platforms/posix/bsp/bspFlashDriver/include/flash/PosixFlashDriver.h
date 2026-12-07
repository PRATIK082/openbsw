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

#include "bsp/flash/IFlashDriver.h"

#include <cstdint>
#include <vector>

namespace flash
{

/// Memory-backed flash driver for POSIX hosts.
///
/// The driver emulates an erase-before-write NOR flash. It is intentionally
/// small and allocation-backed so tests and the reference application can run
/// without real flash hardware.
class PosixFlashDriver final : public IFlashDriver
{
public:
    PosixFlashDriver();
    explicit PosixFlashDriver(uint32_t size);

    PosixFlashDriver(PosixFlashDriver const&)            = delete;
    PosixFlashDriver& operator=(PosixFlashDriver const&) = delete;
    PosixFlashDriver(PosixFlashDriver&&)                 = delete;
    PosixFlashDriver& operator=(PosixFlashDriver&&)      = delete;

    /// Reset the emulated flash to its erased state (all bytes 0xFF).
    void init();

    FlashOperationStatus read(uint32_t source, uint8_t* destination, uint32_t size) override;

    FlashOperationStatus write(uint32_t destination, uint8_t const* source, uint32_t size) override;

    FlashOperationStatus erase(uint32_t address, uint32_t size) override;

    FlashOperationStatus flush() override;

    FlashOperationStatus getBlockSize(uint32_t blockStartAddress, uint32_t& blockSize) override;

    uint32_t getSize() const { return static_cast<uint32_t>(_memory.size()); }

private:
    bool isRangeValid(uint32_t address, uint32_t size) const;

    std::vector<uint8_t> _memory;
};

} // namespace flash
