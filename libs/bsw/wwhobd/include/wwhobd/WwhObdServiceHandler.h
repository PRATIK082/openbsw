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
 * \req SYS-MW-012 WWH-OBD service handling.
 * \trace TEST: WwhObdServiceHandlerTest (libs/bsw/wwhobd/test)
 */

#pragma once

#include <cstdint>

#include <wwhobd/IWwhObdDataProvider.h>
#include <wwhobd/IWwhObdDtcProvider.h>

namespace wwhobd
{

/// Service id ReadDataByIdentifier.
static constexpr uint8_t SID_READ_DATA_BY_IDENTIFIER = 0x22U;

/// Service id ReadDTCInformation.
static constexpr uint8_t SID_READ_DTC_INFORMATION = 0x19U;

/// Service id ClearDiagnosticInformation.
static constexpr uint8_t SID_CLEAR_DIAGNOSTIC_INFORMATION = 0x14U;

/// ReadDTCInformation sub-function reportDTCByStatusMask.
static constexpr uint8_t DTC_REPORT_BY_STATUS_MASK = 0x02U;

/// ReadDTCInformation sub-function reportDTCSnapshotIdentification.
static constexpr uint8_t DTC_REPORT_SNAPSHOT_IDENTIFICATION = 0x03U;

/// ReadDTCInformation sub-function reportSupportedDTC.
static constexpr uint8_t DTC_REPORT_SUPPORTED_DTC = 0x0AU;

/// Status availability mask reported by the DTC information services.
static constexpr uint8_t DTC_STATUS_AVAILABILITY_MASK = 0xFFU;

/// Status byte reported for every DTC (the provider carries no status).
static constexpr uint8_t DTC_STATUS = 0xFFU;

/// Group of DTCs selecting all DTCs (service 0x14).
static constexpr uint32_t GROUP_ALL_DTCS = 0xFFFFFFU;

/// Group of DTCs selecting the emissions-related DTCs (service 0x14).
static constexpr uint32_t GROUP_EMISSIONS_RELATED = 0x00FFFFU;

/// Negative response codes used by the handler (ISO 14229-1).
static constexpr uint8_t NRC_SERVICE_NOT_SUPPORTED = 0x11U;
static constexpr uint8_t NRC_INCORRECT_LENGTH      = 0x13U;
static constexpr uint8_t NRC_REQUEST_OUT_OF_RANGE  = 0x31U;

/// Outcome of WwhObdServiceHandler::handle.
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
 * Handles the WWH-OBD (ISO 27145) diagnostic services 0x14, 0x19 and 0x22.
 *
 * Wire format: positive responses start with the request service id plus 0x40
 * and echo the identifier (DID, DTC sub-function). Negative responses are
 * 0x7F, service id, negative response code.
 *
 * Supported subset:
 * - 0x22 ReadDataByIdentifier for a single DID. The DID value is supplied by
 *   the IWwhObdDataProvider.
 * - 0x19 ReadDTCInformation sub-functions 0x02 (reportDTCByStatusMask),
 *   0x03 (reportDTCSnapshotIdentification) and 0x0A (reportSupportedDTC).
 * - 0x14 ClearDiagnosticInformation for the all-DTCs and emissions-related
 *   groups.
 */
class WwhObdServiceHandler
{
public:
    WwhObdServiceHandler(IWwhObdDataProvider const& dataProvider, IWwhObdDtcProvider& dtcProvider);

    WwhObdServiceHandler(WwhObdServiceHandler const&)            = delete;
    WwhObdServiceHandler& operator=(WwhObdServiceHandler const&) = delete;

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
    Result handleReadDataByIdentifier(
        uint8_t const* request,
        uint16_t requestLength,
        uint8_t* response,
        uint16_t capacity,
        uint16_t& length);
    Result handleReadDtcInformation(
        uint8_t const* request,
        uint16_t requestLength,
        uint8_t* response,
        uint16_t capacity,
        uint16_t& length);
    Result handleClearDiagnosticInformation(
        uint8_t const* request,
        uint16_t requestLength,
        uint8_t* response,
        uint16_t capacity,
        uint16_t& length);

    IWwhObdDataProvider const& _dataProvider;
    IWwhObdDtcProvider& _dtcProvider;
};

} // namespace wwhobd
