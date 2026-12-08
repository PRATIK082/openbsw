/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <obd2/Odb2ServiceHandler.h>

#include <cstring>

namespace obd2
{
namespace
{

/// Bitmap of the supported mode 0x01 PIDs: 0x04, 0x05, 0x0C, 0x0D, 0x0F, 0x11.
uint8_t const SUPPORTED_PID_BITMAP[4] = {0x18U, 0x1AU, 0x80U, 0x00U};

/// Bitmap of the supported mode 0x09 PIDs: 0x02, 0x04.
uint8_t const SUPPORTED_VEHICLE_INFO_BITMAP[4] = {0x50U, 0x00U, 0x00U, 0x00U};

/// Empty supported-test bitmap used by the mode 0x05 and 0x06 stubs.
uint8_t const EMPTY_TEST_BITMAP[4] = {0x00U, 0x00U, 0x00U, 0x00U};

static constexpr size_t VIN_LENGTH = 17U;

uint8_t percentToByte(float percent)
{
    float const scaled = (percent * 255.0F) / 100.0F;
    if (scaled <= 0.0F)
    {
        return 0U;
    }
    if (scaled >= 255.0F)
    {
        return 255U;
    }
    return static_cast<uint8_t>(scaled + 0.5F);
}

uint8_t temperatureToByte(int16_t celsius)
{
    int32_t const offset = static_cast<int32_t>(celsius) + 40;
    if (offset < 0)
    {
        return 0U;
    }
    if (offset > 255)
    {
        return 255U;
    }
    return static_cast<uint8_t>(offset);
}

Result writeNegative(
    uint8_t* response,
    uint16_t capacity,
    uint16_t& length,
    uint8_t serviceId,
    uint8_t negativeResponseCode)
{
    if (capacity < 3U)
    {
        length = 0U;
        return Result::BufferTooSmall;
    }
    response[0] = 0x7FU;
    response[1] = serviceId;
    response[2] = negativeResponseCode;
    length      = 3U;
    return Result::Ok;
}

Result writePositive(
    uint8_t* response,
    uint16_t capacity,
    uint16_t& length,
    uint8_t serviceId,
    uint8_t pid,
    uint8_t const* data,
    uint16_t dataLength)
{
    uint32_t const needed = 2U + static_cast<uint32_t>(dataLength);
    if (static_cast<uint32_t>(capacity) < needed)
    {
        length = 0U;
        return Result::BufferTooSmall;
    }
    response[0] = static_cast<uint8_t>(serviceId + 0x40U);
    response[1] = pid;
    for (uint16_t i = 0U; i < dataLength; ++i)
    {
        response[2U + i] = data[i];
    }
    length = static_cast<uint16_t>(needed);
    return Result::Ok;
}

/// Positive response with a message count byte before the payload (mode 0x09).
Result writeMessageCountPid(
    uint8_t* response,
    uint16_t capacity,
    uint16_t& length,
    uint8_t serviceId,
    uint8_t pid,
    uint8_t const* payload,
    uint16_t payloadLength)
{
    uint32_t const needed = 3U + static_cast<uint32_t>(payloadLength);
    if (static_cast<uint32_t>(capacity) < needed)
    {
        length = 0U;
        return Result::BufferTooSmall;
    }
    response[0] = static_cast<uint8_t>(serviceId + 0x40U);
    response[1] = pid;
    response[2] = 0x01U;
    for (uint16_t i = 0U; i < payloadLength; ++i)
    {
        response[3U + i] = payload[i];
    }
    length = static_cast<uint16_t>(needed);
    return Result::Ok;
}

Result writeDtcList(
    uint8_t* response, uint16_t capacity, uint16_t& length, uint8_t serviceId, DtcList const& dtcs)
{
    uint32_t const needed = 2U + (2U * static_cast<uint32_t>(dtcs.size()));
    if (static_cast<uint32_t>(capacity) < needed)
    {
        length = 0U;
        return Result::BufferTooSmall;
    }
    response[0] = static_cast<uint8_t>(serviceId + 0x40U);
    response[1] = static_cast<uint8_t>(dtcs.size());
    for (size_t i = 0U; i < dtcs.size(); ++i)
    {
        response[2U + (2U * i)] = static_cast<uint8_t>(dtcs[i] >> 8U);
        response[3U + (2U * i)] = static_cast<uint8_t>(dtcs[i] & 0xFFU);
    }
    length = static_cast<uint16_t>(needed);
    return Result::Ok;
}

} // namespace

Odb2ServiceHandler::Odb2ServiceHandler(
    IOdbDataProvider const& dataProvider, IDtcProvider& dtcProvider)
: _dataProvider(dataProvider), _dtcProvider(dtcProvider)
{}

Result Odb2ServiceHandler::handle(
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
        case 0x01U:
            return handleCurrentData(
                request, requestLength, response, responseCapacity, responseLength);
        case 0x02U:
            return handleFreezeFrame(
                request, requestLength, response, responseCapacity, responseLength);
        case 0x03U:
            return handleStoredDtcs(
                request, requestLength, response, responseCapacity, responseLength);
        case 0x04U:
            return handleClearDtcs(
                request, requestLength, response, responseCapacity, responseLength);
        case 0x05U:
            return handleO2SensorMonitoring(
                request, requestLength, response, responseCapacity, responseLength);
        case 0x06U:
            return handleOnBoardMonitoring(
                request, requestLength, response, responseCapacity, responseLength);
        case 0x07U:
            return handlePendingDtcs(
                request, requestLength, response, responseCapacity, responseLength);
        case 0x08U:
            return handleControlOperation(
                request, requestLength, response, responseCapacity, responseLength);
        case 0x09U:
            return handleVehicleInfo(
                request, requestLength, response, responseCapacity, responseLength);
        case 0x0AU:
            return handlePermanentDtcs(
                request, requestLength, response, responseCapacity, responseLength);
        default:
            return writeNegative(
                response, responseCapacity, responseLength, request[0], NRC_SERVICE_NOT_SUPPORTED);
    }
}

Result Odb2ServiceHandler::handleCurrentData(
    uint8_t const* request,
    uint16_t requestLength,
    uint8_t* response,
    uint16_t capacity,
    uint16_t& length)
{
    if (requestLength != 2U)
    {
        return writeNegative(response, capacity, length, 0x01U, NRC_INCORRECT_LENGTH);
    }

    uint8_t const pid       = request[1];
    LiveData const liveData = _dataProvider.getLiveData();

    switch (pid)
    {
        case 0x00U:
            return writePositive(
                response,
                capacity,
                length,
                0x01U,
                pid,
                SUPPORTED_PID_BITMAP,
                sizeof(SUPPORTED_PID_BITMAP));
        case 0x04U:
        {
            uint8_t const value = percentToByte(liveData.engineLoadPercent);
            return writePositive(response, capacity, length, 0x01U, pid, &value, 1U);
        }
        case 0x05U:
        {
            uint8_t const value = temperatureToByte(liveData.coolantTemperatureC);
            return writePositive(response, capacity, length, 0x01U, pid, &value, 1U);
        }
        case 0x0CU:
        {
            uint32_t const raw     = static_cast<uint32_t>(liveData.engineRpm) * 4U;
            uint16_t const clamped = static_cast<uint16_t>((raw > 0xFFFFU) ? 0xFFFFU : raw);
            uint8_t const data[2]
                = {static_cast<uint8_t>(clamped >> 8U), static_cast<uint8_t>(clamped & 0xFFU)};
            return writePositive(response, capacity, length, 0x01U, pid, data, 2U);
        }
        case 0x0DU:
            return writePositive(
                response, capacity, length, 0x01U, pid, &liveData.vehicleSpeedKmh, 1U);
        case 0x0FU:
        {
            uint8_t const value = temperatureToByte(liveData.intakeAirTemperatureC);
            return writePositive(response, capacity, length, 0x01U, pid, &value, 1U);
        }
        case 0x11U:
        {
            uint8_t const value = percentToByte(liveData.throttlePositionPercent);
            return writePositive(response, capacity, length, 0x01U, pid, &value, 1U);
        }
        default:
            return writeNegative(response, capacity, length, 0x01U, NRC_SUBFUNCTION_NOT_SUPPORTED);
    }
}

Result Odb2ServiceHandler::handleFreezeFrame(
    uint8_t const* request,
    uint16_t requestLength,
    uint8_t* response,
    uint16_t capacity,
    uint16_t& length)
{
    if (requestLength != 3U)
    {
        return writeNegative(response, capacity, length, 0x02U, NRC_INCORRECT_LENGTH);
    }

    uint8_t const pid   = request[1];
    uint8_t const frame = request[2];
    if (pid != 0x02U)
    {
        return writeNegative(response, capacity, length, 0x02U, NRC_SUBFUNCTION_NOT_SUPPORTED);
    }

    uint16_t dtc = 0U;
    if (!_dataProvider.getFreezeFrameDtc(frame, dtc))
    {
        return writeNegative(response, capacity, length, 0x02U, NRC_SUBFUNCTION_NOT_SUPPORTED);
    }

    uint8_t const data[3]
        = {frame, static_cast<uint8_t>(dtc >> 8U), static_cast<uint8_t>(dtc & 0xFFU)};
    return writePositive(response, capacity, length, 0x02U, pid, data, sizeof(data));
}

Result Odb2ServiceHandler::handleStoredDtcs(
    uint8_t const*, uint16_t requestLength, uint8_t* response, uint16_t capacity, uint16_t& length)
{
    if (requestLength != 1U)
    {
        return writeNegative(response, capacity, length, 0x03U, NRC_INCORRECT_LENGTH);
    }
    return writeDtcList(response, capacity, length, 0x03U, _dtcProvider.getStoredDtcs());
}

Result Odb2ServiceHandler::handleClearDtcs(
    uint8_t const*, uint16_t requestLength, uint8_t* response, uint16_t capacity, uint16_t& length)
{
    if (requestLength != 1U)
    {
        return writeNegative(response, capacity, length, 0x04U, NRC_INCORRECT_LENGTH);
    }
    if (capacity < 1U)
    {
        length = 0U;
        return Result::BufferTooSmall;
    }
    _dtcProvider.clear();
    response[0] = 0x44U;
    length      = 1U;
    return Result::Ok;
}

Result Odb2ServiceHandler::handleO2SensorMonitoring(
    uint8_t const* request,
    uint16_t requestLength,
    uint8_t* response,
    uint16_t capacity,
    uint16_t& length)
{
    if (requestLength != 2U)
    {
        return writeNegative(response, capacity, length, 0x05U, NRC_INCORRECT_LENGTH);
    }
    if (request[1] != 0x00U)
    {
        return writeNegative(response, capacity, length, 0x05U, NRC_SUBFUNCTION_NOT_SUPPORTED);
    }
    return writePositive(
        response,
        capacity,
        length,
        0x05U,
        request[1],
        EMPTY_TEST_BITMAP,
        sizeof(EMPTY_TEST_BITMAP));
}

Result Odb2ServiceHandler::handleOnBoardMonitoring(
    uint8_t const* request,
    uint16_t requestLength,
    uint8_t* response,
    uint16_t capacity,
    uint16_t& length)
{
    if (requestLength != 2U)
    {
        return writeNegative(response, capacity, length, 0x06U, NRC_INCORRECT_LENGTH);
    }
    if (request[1] != 0x00U)
    {
        return writeNegative(response, capacity, length, 0x06U, NRC_SUBFUNCTION_NOT_SUPPORTED);
    }
    return writePositive(
        response,
        capacity,
        length,
        0x06U,
        request[1],
        EMPTY_TEST_BITMAP,
        sizeof(EMPTY_TEST_BITMAP));
}

Result Odb2ServiceHandler::handlePendingDtcs(
    uint8_t const*, uint16_t requestLength, uint8_t* response, uint16_t capacity, uint16_t& length)
{
    if (requestLength != 1U)
    {
        return writeNegative(response, capacity, length, 0x07U, NRC_INCORRECT_LENGTH);
    }
    return writeDtcList(response, capacity, length, 0x07U, _dtcProvider.getPendingDtcs());
}

Result Odb2ServiceHandler::handleControlOperation(
    uint8_t const* request,
    uint16_t requestLength,
    uint8_t* response,
    uint16_t capacity,
    uint16_t& length)
{
    if (requestLength != 2U)
    {
        return writeNegative(response, capacity, length, 0x08U, NRC_INCORRECT_LENGTH);
    }
    if (request[1] != 0x00U)
    {
        return writeNegative(response, capacity, length, 0x08U, NRC_SUBFUNCTION_NOT_SUPPORTED);
    }
    return writePositive(response, capacity, length, 0x08U, request[1], nullptr, 0U);
}

Result Odb2ServiceHandler::handleVehicleInfo(
    uint8_t const* request,
    uint16_t requestLength,
    uint8_t* response,
    uint16_t capacity,
    uint16_t& length)
{
    if (requestLength != 2U)
    {
        return writeNegative(response, capacity, length, 0x09U, NRC_INCORRECT_LENGTH);
    }

    uint8_t const pid = request[1];
    switch (pid)
    {
        case 0x00U:
            return writePositive(
                response,
                capacity,
                length,
                0x09U,
                pid,
                SUPPORTED_VEHICLE_INFO_BITMAP,
                sizeof(SUPPORTED_VEHICLE_INFO_BITMAP));
        case 0x02U:
        {
            char const* vin = _dataProvider.getVin();
            if ((vin == nullptr) || (std::strlen(vin) != VIN_LENGTH))
            {
                return writeNegative(
                    response, capacity, length, 0x09U, NRC_SUBFUNCTION_NOT_SUPPORTED);
            }
            return writeMessageCountPid(
                response,
                capacity,
                length,
                0x09U,
                pid,
                reinterpret_cast<uint8_t const*>(vin),
                static_cast<uint16_t>(VIN_LENGTH));
        }
        case 0x04U:
        {
            char const* calibrationId = _dataProvider.getCalibrationId();
            if (calibrationId == nullptr)
            {
                return writeNegative(
                    response, capacity, length, 0x09U, NRC_SUBFUNCTION_NOT_SUPPORTED);
            }
            size_t const calibrationIdLength = std::strlen(calibrationId);
            if (calibrationIdLength > (0xFFFFU - 3U))
            {
                length = 0U;
                return Result::BufferTooSmall;
            }
            return writeMessageCountPid(
                response,
                capacity,
                length,
                0x09U,
                pid,
                reinterpret_cast<uint8_t const*>(calibrationId),
                static_cast<uint16_t>(calibrationIdLength));
        }
        default:
            return writeNegative(response, capacity, length, 0x09U, NRC_SUBFUNCTION_NOT_SUPPORTED);
    }
}

Result Odb2ServiceHandler::handlePermanentDtcs(
    uint8_t const*, uint16_t requestLength, uint8_t* response, uint16_t capacity, uint16_t& length)
{
    if (requestLength != 1U)
    {
        return writeNegative(response, capacity, length, 0x0AU, NRC_INCORRECT_LENGTH);
    }
    return writeDtcList(response, capacity, length, 0x0AU, _dtcProvider.getPermanentDtcs());
}

} // namespace obd2
