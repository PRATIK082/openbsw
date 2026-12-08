/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <securedpdu/FreshnessStorage.h>

namespace securedpdu
{

InMemoryFreshnessStorage::Entry* InMemoryFreshnessStorage::find(uint32_t pduId)
{
    for (Entry& entry : _entries)
    {
        if (entry.used && (entry.pduId == pduId))
        {
            return &entry;
        }
    }
    return nullptr;
}

InMemoryFreshnessStorage::Entry const* InMemoryFreshnessStorage::find(uint32_t pduId) const
{
    for (Entry const& entry : _entries)
    {
        if (entry.used && (entry.pduId == pduId))
        {
            return &entry;
        }
    }
    return nullptr;
}

bool InMemoryFreshnessStorage::read(uint32_t pduId, FreshnessRecord& record)
{
    Entry const* const entry = find(pduId);
    if (entry == nullptr)
    {
        return false;
    }
    record = entry->record;
    return true;
}

bool InMemoryFreshnessStorage::write(uint32_t pduId, FreshnessRecord const& record)
{
    Entry* entry = find(pduId);
    if (entry == nullptr)
    {
        for (Entry& candidate : _entries)
        {
            if (!candidate.used)
            {
                candidate.used  = true;
                candidate.pduId = pduId;
                entry           = &candidate;
                break;
            }
        }
    }
    if (entry == nullptr)
    {
        return false;
    }
    entry->record = record;
    return true;
}

void InMemoryFreshnessStorage::clear()
{
    for (Entry& entry : _entries)
    {
        entry = Entry{};
    }
}

} // namespace securedpdu
