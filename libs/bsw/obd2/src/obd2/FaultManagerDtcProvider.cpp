/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <obd2/FaultManagerDtcProvider.h>

namespace obd2
{

FaultManagerDtcProvider::FaultManagerDtcProvider(faultmanager::FaultManager& faultManager)
: _faultManager(faultManager)
{}

Dtc FaultManagerDtcProvider::toSaeDtc(uint32_t udsDtc)
{
    // ISO 14229 DTC layout: type/code high byte, code low byte, failure type.
    // SAE J2012 keeps the first two bytes, the failure type is not transmitted.
    return static_cast<Dtc>(udsDtc >> 8U);
}

DtcList FaultManagerDtcProvider::getStoredDtcs() const
{
    DtcList result{};
    auto const stored = _faultManager.getStoredDtcs();
    for (auto const dtc : stored)
    {
        if (result.full())
        {
            break;
        }
        result.push_back(toSaeDtc(dtc));
    }
    return result;
}

DtcList FaultManagerDtcProvider::getPendingDtcs() const
{
    DtcList result{};
    auto const entries = _faultManager.getDtcsWithStatus();
    for (auto const& entry : entries)
    {
        if (result.full())
        {
            break;
        }
        if ((entry.status & faultmanager::STATUS_PENDING) != 0U)
        {
            result.push_back(toSaeDtc(entry.dtc));
        }
    }
    return result;
}

DtcList FaultManagerDtcProvider::getPermanentDtcs() const
{
    // FaultManager does not expose permanent DTCs through its public API.
    return DtcList{};
}

void FaultManagerDtcProvider::clear() { _faultManager.clearAllDtcs(); }

} // namespace obd2
