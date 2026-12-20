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

#include <wwhobd/IWwhObdDtcProvider.h>

namespace wwhobd
{

/// In-memory IWwhObdDtcProvider for tests and simulations.
class InMemoryWwhObdDtcProvider : public IWwhObdDtcProvider
{
public:
    WwhObdDtcList getDtcs() const override { return _dtcs; }

    void clear() override { _dtcs.clear(); }

    bool supportsSnapshotIdentification() const override { return _snapshotSupported; }

    SnapshotIdentificationList getSnapshotIdentifications() const override
    {
        return _snapshotIdentifications;
    }

    void setDtcs(WwhObdDtcList const& dtcs) { _dtcs = dtcs; }

    void setSnapshotSupported(bool supported) { _snapshotSupported = supported; }

    void setSnapshotIdentifications(SnapshotIdentificationList const& records)
    {
        _snapshotIdentifications = records;
    }

private:
    WwhObdDtcList _dtcs{};
    bool _snapshotSupported{false};
    SnapshotIdentificationList _snapshotIdentifications{};
};

} // namespace wwhobd
