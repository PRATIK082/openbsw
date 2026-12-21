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
 * \req SYS-MW-011 OBD-II diagnostic service handling.
 * \trace TEST: Odb2ServiceHandlerTest (libs/bsw/obd2/test)
 */

#pragma once

#include <obd2/IDtcProvider.h>
#include <obd2/IOdbDataProvider.h>

#include <cstdint>

namespace obd2
{

/// Negative response codes used by the handler (ISO 14229-1).
static constexpr uint8_t NRC_SERVICE_NOT_SUPPORTED     = 0x11U;
static constexpr uint8_t NRC_SUBFUNCTION_NOT_SUPPORTED = 0x12U;
static constexpr uint8_t NRC_INCORRECT_LENGTH          = 0x13U;

/// Outcome of Odb2ServiceHandler::handle.
enum class Result : uint8_t
{
    /// A positive or negative response was written to the response buffer.
    Ok,
    /// The response buffer is too small for the response. Nothing was written.
    BufferTooSmall,
    /// A null request or response buffer was passed.
    InvalidArgument,
};

/**
 * Handles SAE J1979 diagnostic requests for modes 0x01 to 0x0A.
 *
 * Wire format: the positive response starts with the request service id plus
 * 0x40, followed by the echoed PID and the response data. Negative responses
 * are 0x7F, service id, negative response code.
 *
 * Modes 0x05, 0x06 and 0x08 are minimal stubs: they answer sub-parameter 0x00
 * with an empty supported-test bitmap (0x05, 0x06) or an empty positive echo
 * (0x08), and reject every other sub-parameter with NRC 0x12.
 */
class Odb2ServiceHandler
{
public:
    Odb2ServiceHandler(IOdbDataProvider const& dataProvider, IDtcProvider& dtcProvider);

    Odb2ServiceHandler(Odb2ServiceHandler const&)            = delete;
    Odb2ServiceHandler& operator=(Odb2ServiceHandler const&) = delete;

    /// Handle one request.
    /// \param[in] request Request bytes (service id first).
    /// \param[in] requestLength Number of request bytes.
    /// \param[out] response Response buffer.
    /// \param[in] responseCapacity Size of \p response in bytes.
    /// \param[out] responseLength Number of bytes written to \p response.
    Result handle(
        uint8_t const* request,
        uint16_t requestLength,
        uint8_t* response,
        uint16_t responseCapacity,
        uint16_t& responseLength);

private:
    Result handleCurrentData(
        uint8_t const* request,
        uint16_t requestLength,
        uint8_t* response,
        uint16_t capacity,
        uint16_t& length);
    Result handleFreezeFrame(
        uint8_t const* request,
        uint16_t requestLength,
        uint8_t* response,
        uint16_t capacity,
        uint16_t& length);
    Result handleStoredDtcs(
        uint8_t const* request,
        uint16_t requestLength,
        uint8_t* response,
        uint16_t capacity,
        uint16_t& length);
    Result handleClearDtcs(
        uint8_t const* request,
        uint16_t requestLength,
        uint8_t* response,
        uint16_t capacity,
        uint16_t& length);
    Result handleO2SensorMonitoring(
        uint8_t const* request,
        uint16_t requestLength,
        uint8_t* response,
        uint16_t capacity,
        uint16_t& length);
    Result handleOnBoardMonitoring(
        uint8_t const* request,
        uint16_t requestLength,
        uint8_t* response,
        uint16_t capacity,
        uint16_t& length);
    Result handlePendingDtcs(
        uint8_t const* request,
        uint16_t requestLength,
        uint8_t* response,
        uint16_t capacity,
        uint16_t& length);
    Result handleControlOperation(
        uint8_t const* request,
        uint16_t requestLength,
        uint8_t* response,
        uint16_t capacity,
        uint16_t& length);
    Result handleVehicleInfo(
        uint8_t const* request,
        uint16_t requestLength,
        uint8_t* response,
        uint16_t capacity,
        uint16_t& length);
    Result handlePermanentDtcs(
        uint8_t const* request,
        uint16_t requestLength,
        uint8_t* response,
        uint16_t capacity,
        uint16_t& length);

    IOdbDataProvider const& _dataProvider;
    IDtcProvider& _dtcProvider;
};

} // namespace obd2
