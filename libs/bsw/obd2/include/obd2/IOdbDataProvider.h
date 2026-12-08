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

#include <cstdint>

namespace obd2
{

/// Live values reported through SAE J1979 mode 0x01.
struct LiveData
{
    /// Engine load in percent (0..100).
    float engineLoadPercent{0.0F};
    /// Coolant temperature in degrees Celsius.
    int16_t coolantTemperatureC{0};
    /// Engine speed in revolutions per minute.
    uint16_t engineRpm{0U};
    /// Vehicle speed in km/h.
    uint8_t vehicleSpeedKmh{0U};
    /// Intake air temperature in degrees Celsius.
    int16_t intakeAirTemperatureC{0};
    /// Throttle position in percent (0..100).
    float throttlePositionPercent{0.0F};
    /// Fuel level in percent (0..100).
    float fuelLevelPercent{0.0F};
};

/**
 * Source of live data and vehicle information for the OBD-II service handler.
 *
 * Implementations must keep the returned strings valid for the lifetime of the
 * provider. The VIN is exactly 17 ASCII characters, the calibration id is a
 * NUL terminated ASCII string of arbitrary length.
 */
class IOdbDataProvider
{
public:
    virtual ~IOdbDataProvider() = default;

    virtual LiveData getLiveData() const = 0;

    /// 17 character vehicle identification number (mode 0x09 PID 0x02).
    virtual char const* getVin() const = 0;

    /// Calibration identification (mode 0x09 PID 0x04).
    virtual char const* getCalibrationId() const = 0;

    /// DTC stored for freeze frame \p frameNumber (mode 0x02 PID 0x02).
    /// \return false when no freeze frame is stored for the frame number.
    virtual bool getFreezeFrameDtc(uint8_t frameNumber, uint16_t& dtc) const = 0;
};

} // namespace obd2
