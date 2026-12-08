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
 * \ingroup keym
 */

#pragma once

#include <keym/KeyM.h>
#include <persistence/Persistence.h>

namespace keym
{

/// NvM-backed key storage: key id N is stored in Persistence block
/// (blockBase + N).
class PersistenceKeyStorage : public IKeyStorage
{
public:
    PersistenceKeyStorage(persistence::Persistence& persistence, uint16_t blockBase)
    : _persistence(persistence)
    , _blockBase(blockBase)
    {}

    bool read(uint16_t id, uint8_t* data, uint16_t capacity, uint16_t& length) override;

    bool write(uint16_t id, uint8_t const* data, uint16_t length) override;

    bool erase(uint16_t id) override;

private:
    uint16_t blockId(uint16_t id) const { return static_cast<uint16_t>(_blockBase + id); }

    persistence::Persistence& _persistence;
    uint16_t _blockBase;
};

} // namespace keym
