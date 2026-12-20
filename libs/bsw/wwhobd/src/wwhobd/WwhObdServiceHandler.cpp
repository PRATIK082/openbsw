/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <wwhobd/WwhObdServiceHandler.h>

namespace wwhobd
{
namespace
{

Result writeNegative(
    uint8_t* response,
    uint16_t capacity,
    uint16_t& length,
    uint8_t serviceId,
    uint8_t negativeResponseCode)
{
    length = 0U;
    if (capacity < 3U)
    {
        return Result::BufferTooSmall;
    }
    response[0] = 0x7FU;
    response[1] = serviceId;
    response[2] = negativeResponseCode;
    length      = 3U;
    return Result::Ok;
}

/// Append the 4 byte DTC representation followed by \p trailingByte (status
/// byte or snapshot record number).
void appendDtcRecord(
    uint8_t* response, uint16_t& length, WwhObdDtc const& dtc, uint8_t trailingByte)
{
    uint8_t encoded[WWH_OBD_DTC_SIZE] = {};
    static_cast<void>(encode(dtc, etl::span<uint8_t>(encoded)));
    for (size_t i = 0U; i < WWH_OBD_DTC_SIZE; ++i)
    {
        response[length + i] = encoded[i];
    }
    response[length + WWH_OBD_DTC_SIZE] = trailingByte;
    length                              = static_cast<uint16_t>(length + WWH_OBD_DTC_SIZE + 1U);
}

/// Number of bytes of a list of DTC records (4 byte DTC plus trailing byte).
size_t dtcRecordBytes(size_t numberOfDtcs) { return numberOfDtcs * (WWH_OBD_DTC_SIZE + 1U); }

} // namespace

WwhObdServiceHandler::WwhObdServiceHandler(
    IWwhObdDataProvider const& dataProvider, IWwhObdDtcProvider& dtcProvider)
: _dataProvider(dataProvider), _dtcProvider(dtcProvider)
{}

Result WwhObdServiceHandler::handle(
    uint8_t const* request,
    uint16_t requestLength,
    uint8_t* response,
    uint16_t responseCapacity,
    uint16_t& responseLength)
{
    responseLength = 0U;
    if ((request == nullptr) || (response == nullptr))
    {
        return Result::InvalidArgument;
    }
    if (requestLength == 0U)
    {
        return writeNegative(
            response, responseCapacity, responseLength, 0x00U, NRC_INCORRECT_LENGTH);
    }

    switch (request[0])
    {
        case SID_CLEAR_DIAGNOSTIC_INFORMATION:
            return handleClearDiagnosticInformation(
                request, requestLength, response, responseCapacity, responseLength);
        case SID_READ_DTC_INFORMATION:
            return handleReadDtcInformation(
                request, requestLength, response, responseCapacity, responseLength);
        case SID_READ_DATA_BY_IDENTIFIER:
            return handleReadDataByIdentifier(
                request, requestLength, response, responseCapacity, responseLength);
        default:
            return writeNegative(
                response, responseCapacity, responseLength, request[0], NRC_SERVICE_NOT_SUPPORTED);
    }
}

Result WwhObdServiceHandler::handleReadDataByIdentifier(
    uint8_t const* request,
    uint16_t requestLength,
    uint8_t* response,
    uint16_t capacity,
    uint16_t& length)
{
    length = 0U;
    if (requestLength != 3U)
    {
        return writeNegative(
            response, capacity, length, SID_READ_DATA_BY_IDENTIFIER, NRC_INCORRECT_LENGTH);
    }

    uint16_t const did = static_cast<uint16_t>(
        (static_cast<uint16_t>(request[1]) << 8U) | static_cast<uint16_t>(request[2]));
    etl::span<uint8_t const> const data = _dataProvider.getDidData(did);
    if (data.empty())
    {
        return writeNegative(
            response, capacity, length, SID_READ_DATA_BY_IDENTIFIER, NRC_REQUEST_OUT_OF_RANGE);
    }

    size_t const needed = 3U + data.size();
    if ((needed > 0xFFFFU) || (static_cast<size_t>(capacity) < needed))
    {
        return Result::BufferTooSmall;
    }

    response[0] = static_cast<uint8_t>(SID_READ_DATA_BY_IDENTIFIER + 0x40U);
    response[1] = request[1];
    response[2] = request[2];
    for (size_t i = 0U; i < data.size(); ++i)
    {
        response[3U + i] = data[i];
    }
    length = static_cast<uint16_t>(needed);
    return Result::Ok;
}

Result WwhObdServiceHandler::handleReadDtcInformation(
    uint8_t const* request,
    uint16_t requestLength,
    uint8_t* response,
    uint16_t capacity,
    uint16_t& length)
{
    length = 0U;
    if (requestLength < 2U)
    {
        return writeNegative(
            response, capacity, length, SID_READ_DTC_INFORMATION, NRC_INCORRECT_LENGTH);
    }

    uint8_t const subFunction = request[1];
    switch (subFunction)
    {
        case DTC_REPORT_BY_STATUS_MASK:
        {
            if (requestLength != 3U)
            {
                return writeNegative(
                    response, capacity, length, SID_READ_DTC_INFORMATION, NRC_INCORRECT_LENGTH);
            }
            uint8_t const statusMask = request[2];
            WwhObdDtcList const dtcs = _dtcProvider.getDtcs();
            bool const matches       = (statusMask & DTC_STATUS) != 0U;
            size_t const count       = matches ? dtcs.size() : 0U;
            size_t const needed      = 3U + dtcRecordBytes(count);
            if (static_cast<size_t>(capacity) < needed)
            {
                return Result::BufferTooSmall;
            }
            response[0] = static_cast<uint8_t>(SID_READ_DTC_INFORMATION + 0x40U);
            response[1] = subFunction;
            response[2] = DTC_STATUS_AVAILABILITY_MASK;
            length      = 3U;
            for (size_t i = 0U; i < count; ++i)
            {
                appendDtcRecord(response, length, dtcs[i], DTC_STATUS);
            }
            return Result::Ok;
        }
        case DTC_REPORT_SNAPSHOT_IDENTIFICATION:
        {
            if (requestLength != 2U)
            {
                return writeNegative(
                    response, capacity, length, SID_READ_DTC_INFORMATION, NRC_INCORRECT_LENGTH);
            }
            if (!_dtcProvider.supportsSnapshotIdentification())
            {
                return writeNegative(
                    response, capacity, length, SID_READ_DTC_INFORMATION, NRC_REQUEST_OUT_OF_RANGE);
            }
            SnapshotIdentificationList const records = _dtcProvider.getSnapshotIdentifications();
            size_t const needed                      = 2U + dtcRecordBytes(records.size());
            if (static_cast<size_t>(capacity) < needed)
            {
                return Result::BufferTooSmall;
            }
            response[0] = static_cast<uint8_t>(SID_READ_DTC_INFORMATION + 0x40U);
            response[1] = subFunction;
            length      = 2U;
            for (auto const& record : records)
            {
                appendDtcRecord(response, length, record.dtc, record.recordNumber);
            }
            return Result::Ok;
        }
        case DTC_REPORT_SUPPORTED_DTC:
        {
            if (requestLength != 2U)
            {
                return writeNegative(
                    response, capacity, length, SID_READ_DTC_INFORMATION, NRC_INCORRECT_LENGTH);
            }
            WwhObdDtcList const dtcs = _dtcProvider.getDtcs();
            size_t const needed      = 3U + dtcRecordBytes(dtcs.size());
            if (static_cast<size_t>(capacity) < needed)
            {
                return Result::BufferTooSmall;
            }
            response[0] = static_cast<uint8_t>(SID_READ_DTC_INFORMATION + 0x40U);
            response[1] = subFunction;
            response[2] = DTC_STATUS_AVAILABILITY_MASK;
            length      = 3U;
            for (auto const& dtc : dtcs)
            {
                appendDtcRecord(response, length, dtc, DTC_STATUS);
            }
            return Result::Ok;
        }
        default:
            return writeNegative(
                response, capacity, length, SID_READ_DTC_INFORMATION, NRC_REQUEST_OUT_OF_RANGE);
    }
}

Result WwhObdServiceHandler::handleClearDiagnosticInformation(
    uint8_t const* request,
    uint16_t requestLength,
    uint8_t* response,
    uint16_t capacity,
    uint16_t& length)
{
    length = 0U;
    if (requestLength != 4U)
    {
        return writeNegative(
            response, capacity, length, SID_CLEAR_DIAGNOSTIC_INFORMATION, NRC_INCORRECT_LENGTH);
    }

    uint32_t const group = (static_cast<uint32_t>(request[1]) << 16U)
                           | (static_cast<uint32_t>(request[2]) << 8U)
                           | static_cast<uint32_t>(request[3]);
    if ((group != GROUP_ALL_DTCS) && (group != GROUP_EMISSIONS_RELATED))
    {
        return writeNegative(
            response, capacity, length, SID_CLEAR_DIAGNOSTIC_INFORMATION, NRC_REQUEST_OUT_OF_RANGE);
    }
    if (capacity < 1U)
    {
        return Result::BufferTooSmall;
    }

    _dtcProvider.clear();
    response[0] = static_cast<uint8_t>(SID_CLEAR_DIAGNOSTIC_INFORMATION + 0x40U);
    length      = 1U;
    return Result::Ok;
}

} // namespace wwhobd
