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

#include <obd2/IDtcProvider.h>

#include <faultmanager/FaultManager.h>

namespace obd2
{

/**
 * Adapts faultmanager::FaultManager to IDtcProvider.
 *
 * faultmanager stores 24 bit ISO 14229 DTCs (type, code, failure type). The
 * OBD-II wire format uses the 16 bit SAE J2012 code, which is the first two
 * bytes of the ISO 14229 DTC, so the failure type byte is dropped.
 *
 * Limitation: FaultManager offers no public accessor for permanent DTCs, so
 * getPermanentDtcs() returns an empty list. Mode 0x04 maps to clearAllDtcs(),
 * which keeps permanent DTCs.
 */
class FaultManagerDtcProvider : public IDtcProvider
{
public:
    explicit FaultManagerDtcProvider(faultmanager::FaultManager& faultManager);

    DtcList getStoredDtcs() const override;
    DtcList getPendingDtcs() const override;
    DtcList getPermanentDtcs() const override;
    void clear() override;

    /// Convert a 24 bit ISO 14229 DTC to the 16 bit SAE J2012 representation.
    static Dtc toSaeDtc(uint32_t udsDtc);

private:
    faultmanager::FaultManager& _faultManager;
};

} // namespace obd2
