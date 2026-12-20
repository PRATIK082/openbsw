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

#include <obd2/IOdbDataProvider.h>

#include <cstdint>
#include <map>
#include <string>

namespace obd2
{

/// In-memory IOdbDataProvider for tests and simulations.
class InMemoryOdbDataProvider : public IOdbDataProvider
{
public:
    LiveData getLiveData() const override { return _liveData; }

    char const* getVin() const override { return _vin.c_str(); }

    char const* getCalibrationId() const override { return _calibrationId.c_str(); }

    bool getFreezeFrameDtc(uint8_t frameNumber, uint16_t& dtc) const override;

    void setLiveData(LiveData const& liveData) { _liveData = liveData; }

    void setVin(char const* vin) { _vin = (vin != nullptr) ? vin : ""; }

    void setCalibrationId(char const* calibrationId)
    {
        _calibrationId = (calibrationId != nullptr) ? calibrationId : "";
    }

    void setFreezeFrameDtc(uint8_t frameNumber, uint16_t dtc) { _freezeFrames[frameNumber] = dtc; }

    void clearFreezeFrames() { _freezeFrames.clear(); }

private:
    LiveData _liveData{};
    std::string _vin{"00000000000000000"};
    std::string _calibrationId{};
    std::map<uint8_t, uint16_t> _freezeFrames{};
};

} // namespace obd2
