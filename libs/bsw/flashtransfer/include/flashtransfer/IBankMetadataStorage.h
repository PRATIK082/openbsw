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

namespace flashtransfer
{

/// Storage backend for the BankMetadata record (flash, EEPROM or RAM).
class IBankMetadataStorage
{
public:
    virtual ~IBankMetadataStorage() = default;

    /// Reads the newest valid record. Returns false when no valid record
    /// exists.
    virtual bool load(BankMetadata& metadata) = 0;

    /// Persists a record. Implementations must not leave a corrupted record
    /// behind when the write is interrupted.
    virtual bool save(BankMetadata const& metadata) = 0;

    /// Removes all stored records.
    virtual bool erase() = 0;
};

} // namespace flashtransfer
