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
 * \ingroup securedpdu
 */

#pragma once

#include <persistence/Persistence.h>
#include <securedpdu/FreshnessStorage.h>

#include <cstdint>

namespace securedpdu
{

/// NvM-backed freshness storage: PDU N is stored in Persistence block
/// (blockBase + N).
class PersistenceFreshnessStorage : public IFreshnessStorage
{
public:
    PersistenceFreshnessStorage(persistence::Persistence& persistence, uint16_t blockBase);

    bool read(uint32_t pduId, FreshnessRecord& record) override;

    bool write(uint32_t pduId, FreshnessRecord const& record) override;

    /// Serialized record: transmit counter (4), last accepted counter (4),
    /// format/flags (1).
    static constexpr uint16_t RECORD_SIZE = 9U;

private:
    bool blockId(uint32_t pduId, uint16_t& id) const;

    persistence::Persistence& _persistence;
    uint16_t _blockBase;
};

} // namespace securedpdu
