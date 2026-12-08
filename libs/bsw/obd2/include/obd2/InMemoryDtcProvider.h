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

namespace obd2
{

/// In-memory IDtcProvider for tests and simulations.
class InMemoryDtcProvider : public IDtcProvider
{
public:
    DtcList getStoredDtcs() const override { return _storedDtcs; }

    DtcList getPendingDtcs() const override { return _pendingDtcs; }

    DtcList getPermanentDtcs() const override { return _permanentDtcs; }

    /// Clears stored and pending DTCs, permanent DTCs are kept.
    void clear() override;

    void setStoredDtcs(DtcList const& dtcs) { _storedDtcs = dtcs; }

    void setPendingDtcs(DtcList const& dtcs) { _pendingDtcs = dtcs; }

    void setPermanentDtcs(DtcList const& dtcs) { _permanentDtcs = dtcs; }

private:
    DtcList _storedDtcs{};
    DtcList _pendingDtcs{};
    DtcList _permanentDtcs{};
};

} // namespace obd2
