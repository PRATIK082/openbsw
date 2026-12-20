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

#include <securedpdu/FreshnessStorage.h>

#include <cstddef>
#include <cstdint>

namespace securedpdu
{

/**
 * Per-PDU monotonic freshness counters with replay protection.
 *
 * The transmit counter is advanced and persisted before a secured PDU is
 * built. The receive side compares an incoming counter with the last accepted
 * one:
 * - a counter ahead of the last accepted value is accepted,
 * - a counter behind it is accepted only within the configured replay window
 *   (for out-of-order delivery) and never moves the window backwards,
 * - an equal counter is a replay and is always rejected.
 *
 * Counters use modular comparison, so the replay window also behaves
 * correctly across the 32-bit wrap-around. Transmit counters do not wrap: once
 * the counter is exhausted the PDU can no longer be secured and must be
 * re-initialized/re-keyed.
 *
 * Every state change is written through IFreshnessStorage before it is
 * committed in RAM, so a restart cannot replay old PDUs.
 */
class FreshnessManager
{
public:
    explicit FreshnessManager(IFreshnessStorage& storage);

    FreshnessManager(FreshnessManager const&)            = delete;
    FreshnessManager& operator=(FreshnessManager const&) = delete;

    /// Register \p pduId with a replay window. Persisted state is loaded once;
    /// calling configure again only updates the window.
    /// \return false if the PDU table is full.
    bool configure(uint32_t pduId, uint8_t replayWindow = 0U);

    bool isConfigured(uint32_t pduId) const;

    /// Advance and persist the transmit counter of \p pduId.
    /// \return false if the PDU is unknown, storage fails or the counter is
    ///         exhausted.
    bool nextTransmitCounter(uint32_t pduId, uint32_t& counter);

    /// Check and persist a received counter of \p pduId.
    /// \return false for replays, counters outside the replay window or
    ///         storage failures.
    bool acceptReceivedCounter(uint32_t pduId, uint32_t counter);

    /// Read the current (RAM) state of \p pduId.
    bool getRecord(uint32_t pduId, FreshnessRecord& record) const;

private:
    struct State
    {
        bool used{false};
        uint8_t replayWindow{0U};
        uint32_t pduId{0U};
        FreshnessRecord record{};
    };

    State* find(uint32_t pduId);
    State const* find(uint32_t pduId) const;

    IFreshnessStorage& _storage;
    State _states[MAX_SECURED_PDUS]{};
};

} // namespace securedpdu
