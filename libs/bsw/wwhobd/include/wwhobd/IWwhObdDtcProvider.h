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
 * \ingroup wwhobd
 */

#pragma once

#include <cstddef>
#include <cstdint>

#include <etl/vector.h>

#include <wwhobd/WwhObdDtc.h>

namespace wwhobd
{

/// Maximum number of DTCs returned per list.
static constexpr size_t MAX_DTCS = 32U;

/// Maximum number of snapshot identification records.
static constexpr size_t MAX_SNAPSHOT_RECORDS = 16U;

using WwhObdDtcList = etl::vector<WwhObdDtc, MAX_DTCS>;

/// Snapshot identification record: a DTC and its snapshot record number.
struct WwhObdSnapshotIdentification
{
    WwhObdDtc dtc{};
    uint8_t recordNumber{0U};
};

inline bool
operator==(WwhObdSnapshotIdentification const& lhs, WwhObdSnapshotIdentification const& rhs)
{
    return (lhs.dtc == rhs.dtc) && (lhs.recordNumber == rhs.recordNumber);
}

using SnapshotIdentificationList = etl::vector<WwhObdSnapshotIdentification, MAX_SNAPSHOT_RECORDS>;

/**
 * Source of the WWH-OBD DTCs reported and cleared by the service handler.
 *
 * The provider stores DTCs without a per-DTC status byte. The service handler
 * therefore reports every DTC with the synthesized status 0xFF and a status
 * availability mask of 0xFF.
 */
class IWwhObdDtcProvider
{
public:
    virtual ~IWwhObdDtcProvider() = default;

    /// Currently stored DTCs.
    virtual WwhObdDtcList getDtcs() const = 0;

    /// Clear all stored DTCs (service 0x14).
    virtual void clear() = 0;

    /// Whether reportDTCSnapshotIdentification (0x19 sub-function 0x03) is
    /// supported. Providers without snapshot storage keep the default.
    virtual bool supportsSnapshotIdentification() const { return false; }

    /// Snapshot identification records. Only called when supported.
    virtual SnapshotIdentificationList getSnapshotIdentifications() const { return {}; }
};

} // namespace wwhobd
