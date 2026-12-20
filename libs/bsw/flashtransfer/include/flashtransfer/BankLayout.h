/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

/**
 * \file
 * \ingroup flashtransfer
 */

#pragma once

#include <flashtransfer/BankMetadata.h>

#include <cstdint>

namespace flashtransfer
{

/// Memory layout of a dual-bank firmware update: two equally usable image
/// banks plus a metadata region.
struct BankLayout
{
    uint32_t bankAAddress{0U};
    uint32_t bankASize{0U};
    uint32_t bankBAddress{0U};
    uint32_t bankBSize{0U};
    uint32_t metadataAddress{0U};
    uint32_t metadataSize{0U};

    /// Both banks must be non-empty and the metadata region must be able to
    /// hold at least one serialized BankMetadata record.
    bool isValid() const
    {
        return (bankASize > 0U) && (bankBSize > 0U)
               && (metadataSize >= BankMetadata::SERIALIZED_SIZE);
    }

    uint32_t address(Bank bank) const
    {
        if (bank == Bank::A)
        {
            return bankAAddress;
        }
        if (bank == Bank::B)
        {
            return bankBAddress;
        }
        return 0U;
    }

    uint32_t size(Bank bank) const
    {
        if (bank == Bank::A)
        {
            return bankASize;
        }
        if (bank == Bank::B)
        {
            return bankBSize;
        }
        return 0U;
    }

    /// True when [startAddress, startAddress + length) lies completely inside
    /// the given bank.
    bool contains(Bank bank, uint32_t startAddress, uint32_t length) const
    {
        if (!isBank(bank) || (length == 0U))
        {
            return false;
        }
        uint64_t const bankStart  = address(bank);
        uint64_t const bankEnd    = bankStart + size(bank);
        uint64_t const rangeStart = startAddress;
        uint64_t const rangeEnd   = rangeStart + length;
        return (rangeStart >= bankStart) && (rangeEnd <= bankEnd);
    }
};

} // namespace flashtransfer
