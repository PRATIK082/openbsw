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
 * \ingroup obd2
 */

#pragma once

#include <cstddef>
#include <cstdint>

#include <etl/vector.h>

namespace obd2
{

/// Maximum number of DTCs returned per list.
static constexpr size_t MAX_DTCS = 32U;

/// SAE J2012 two byte diagnostic trouble code, e.g. 0x0420 for P0420.
using Dtc = uint16_t;

using DtcList = etl::vector<Dtc, MAX_DTCS>;

/// Source of the diagnostic trouble code lists reported by modes 0x03, 0x07 and 0x0A.
class IDtcProvider
{
public:
    virtual ~IDtcProvider() = default;

    /// Confirmed DTCs (mode 0x03).
    virtual DtcList getStoredDtcs() const = 0;

    /// Pending DTCs (mode 0x07).
    virtual DtcList getPendingDtcs() const = 0;

    /// Permanent DTCs (mode 0x0A).
    virtual DtcList getPermanentDtcs() const = 0;

    /// Clear stored and pending DTCs (mode 0x04). Permanent DTCs are retained.
    virtual void clear() = 0;
};

} // namespace obd2
