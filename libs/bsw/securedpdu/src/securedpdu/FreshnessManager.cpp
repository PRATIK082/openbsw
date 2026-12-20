/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <securedpdu/FreshnessManager.h>

namespace securedpdu
{
namespace
{
/// Counters are compared modulo 2^32: a delta below the half range means the
/// received counter is ahead of the reference one.
constexpr uint32_t HALF_RANGE = 0x80000000U;
} // namespace

FreshnessManager::FreshnessManager(IFreshnessStorage& storage) : _storage(storage) {}

FreshnessManager::State* FreshnessManager::find(uint32_t pduId)
{
    for (State& state : _states)
    {
        if (state.used && (state.pduId == pduId))
        {
            return &state;
        }
    }
    return nullptr;
}

FreshnessManager::State const* FreshnessManager::find(uint32_t pduId) const
{
    for (State const& state : _states)
    {
        if (state.used && (state.pduId == pduId))
        {
            return &state;
        }
    }
    return nullptr;
}

bool FreshnessManager::configure(uint32_t pduId, uint8_t replayWindow)
{
    State* state = find(pduId);
    if (state != nullptr)
    {
        state->replayWindow = replayWindow;
        return true;
    }

    for (State& candidate : _states)
    {
        if (!candidate.used)
        {
            candidate              = State{};
            candidate.used         = true;
            candidate.pduId        = pduId;
            candidate.replayWindow = replayWindow;
            // No record yet: keep the defaults (counter 0, receive not synced).
            (void)_storage.read(pduId, candidate.record);
            return true;
        }
    }
    return false;
}

bool FreshnessManager::isConfigured(uint32_t pduId) const
{
    return find(pduId) != nullptr;
}

bool FreshnessManager::nextTransmitCounter(uint32_t pduId, uint32_t& counter)
{
    State* const state = find(pduId);
    if (state == nullptr)
    {
        return false;
    }
    if (state->record.transmitCounter == 0xFFFFFFFFU)
    {
        // Counter space exhausted: never wrap, that would allow replays.
        return false;
    }

    FreshnessRecord next = state->record;
    ++next.transmitCounter;
    if (!_storage.write(pduId, next))
    {
        return false;
    }
    state->record = next;
    counter       = next.transmitCounter;
    return true;
}

bool FreshnessManager::acceptReceivedCounter(uint32_t pduId, uint32_t counter)
{
    State* const state = find(pduId);
    if (state == nullptr)
    {
        return false;
    }

    FreshnessRecord& record = state->record;
    if (!record.receiveInitialized)
    {
        FreshnessRecord next    = record;
        next.lastAcceptedCounter = counter;
        next.receiveInitialized  = true;
        if (!_storage.write(pduId, next))
        {
            return false;
        }
        record = next;
        return true;
    }

    uint32_t const delta = counter - record.lastAcceptedCounter;
    if (delta == 0U)
    {
        // Exact replay of the last accepted counter.
        return false;
    }

    if (delta < HALF_RANGE)
    {
        // Counter is ahead: move the acceptance window forward.
        FreshnessRecord next    = record;
        next.lastAcceptedCounter = counter;
        if (!_storage.write(pduId, next))
        {
            return false;
        }
        record = next;
        return true;
    }

    // Counter is behind: accept only inside the replay window and keep the
    // window where it is.
    uint32_t const distance = 0U - delta;
    return (state->replayWindow > 0U) && (distance <= state->replayWindow);
}

bool FreshnessManager::getRecord(uint32_t pduId, FreshnessRecord& record) const
{
    State const* const state = find(pduId);
    if (state == nullptr)
    {
        return false;
    }
    record = state->record;
    return true;
}

} // namespace securedpdu
