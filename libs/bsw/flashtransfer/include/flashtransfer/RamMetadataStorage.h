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

#include <flashtransfer/IBankMetadataStorage.h>

#include <cstddef>
#include <cstdint>

namespace flashtransfer
{

/// Volatile metadata storage. Useful for tests, simulations and devices
/// without a persistent metadata region.
///
/// The record is kept serialized so that loading exercises the same CRC and
/// format validation as the flash-backed storage.
class RamMetadataStorage : public IBankMetadataStorage
{
public:
    bool load(BankMetadata& metadata) override
    {
        if (!_hasMetadata)
        {
            return false;
        }
        return metadata.deserialize(_data, sizeof(_data));
    }

    bool save(BankMetadata const& metadata) override
    {
        if (!metadata.serialize(_data, sizeof(_data)))
        {
            return false;
        }
        _hasMetadata = true;
        return true;
    }

    bool erase() override
    {
        _hasMetadata = false;
        for (size_t i = 0U; i < sizeof(_data); ++i)
        {
            _data[i] = 0xFFU;
        }
        return true;
    }

    bool hasMetadata() const { return _hasMetadata; }

private:
    uint8_t _data[BankMetadata::SERIALIZED_SIZE]{};
    bool _hasMetadata{false};
};

} // namespace flashtransfer
