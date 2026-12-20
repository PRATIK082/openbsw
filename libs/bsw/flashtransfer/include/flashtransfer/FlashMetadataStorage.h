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

#include <bsp/flash/IFlashDriver.h>
#include <flashtransfer/BankLayout.h>
#include <flashtransfer/IBankMetadataStorage.h>

#include <cstdint>

namespace flashtransfer
{

/// BankMetadata storage in a dedicated flash region.
///
/// When the region is large enough for two records, records are written to
/// alternating slots with an increasing sequence number. A torn write only
/// corrupts one slot, the previous record stays loadable. The region should
/// therefore be sized so that each slot is its own erase sector.
class FlashMetadataStorage : public IBankMetadataStorage
{
public:
    FlashMetadataStorage(::flash::IFlashDriver& driver, uint32_t address, uint32_t size);
    explicit FlashMetadataStorage(::flash::IFlashDriver& driver, BankLayout const& layout);

    bool load(BankMetadata& metadata) override;
    bool save(BankMetadata const& metadata) override;
    bool erase() override;

    uint32_t getAddress() const { return _address; }

    uint32_t getSize() const { return _size; }

    uint32_t getSlotCount() const;
    uint32_t getSlotAddress(uint32_t slot) const;
    uint32_t getSlotSize() const;

private:
    ::flash::IFlashDriver& _driver;
    uint32_t _address;
    uint32_t _size;
};

} // namespace flashtransfer
