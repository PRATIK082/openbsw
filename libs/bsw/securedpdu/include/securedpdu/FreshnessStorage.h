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

#include <cstddef>
#include <cstdint>

namespace securedpdu
{

/// Maximum number of secured PDUs tracked by a FreshnessManager or an
/// InMemoryFreshnessStorage.
static constexpr size_t MAX_SECURED_PDUS = 16U;

/// Persisted freshness state of one secured PDU.
struct FreshnessRecord
{
    /// Last transmit counter handed out for this PDU.
    uint32_t transmitCounter{0U};
    /// Highest received counter accepted so far.
    uint32_t lastAcceptedCounter{0U};
    /// True once a received counter has been accepted at least once.
    bool receiveInitialized{false};
};

/**
 * Storage backend for freshness state.
 *
 * Production implementations map the record to non-volatile memory (see
 * PersistenceFreshnessStorage); tests use InMemoryFreshnessStorage. A read of
 * an unknown PDU returns false and must leave \p record untouched.
 */
class IFreshnessStorage
{
public:
    virtual ~IFreshnessStorage() = default;

    /// Load the record stored for \p pduId.
    /// \return false if no record exists or it cannot be read.
    virtual bool read(uint32_t pduId, FreshnessRecord& record) = 0;

    /// Persist \p record for \p pduId.
    virtual bool write(uint32_t pduId, FreshnessRecord const& record) = 0;
};

/// Volatile freshness storage, mainly for tests and simulation.
class InMemoryFreshnessStorage : public IFreshnessStorage
{
public:
    bool read(uint32_t pduId, FreshnessRecord& record) override;
    bool write(uint32_t pduId, FreshnessRecord const& record) override;

    /// Drop all stored records.
    void clear();

private:
    struct Entry
    {
        bool used{false};
        uint32_t pduId{0U};
        FreshnessRecord record{};
    };

    Entry* find(uint32_t pduId);
    Entry const* find(uint32_t pduId) const;

    Entry _entries[MAX_SECURED_PDUS]{};
};

} // namespace securedpdu
