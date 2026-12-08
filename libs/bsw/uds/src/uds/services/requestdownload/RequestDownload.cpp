/********************************************************************************
 * Copyright (c) 2026 BMW AG
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include "uds/services/requestdownload/RequestDownload.h"

#include "flashtransfer/FlashTransferSession.h"
#include "uds/connection/IncomingDiagConnection.h"
#include "uds/connection/PositiveResponse.h"
#include "uds/session/DiagSession.h"
#include "uds/session/ProgrammingSession.h"

namespace uds
{
namespace
{
DiagReturnCode::Type
mapStatus(flashtransfer::FlashTransferSession::Status const status)
{
    using Status = flashtransfer::FlashTransferSession::Status;
    switch (status)
    {
        case Status::Ok:
            return DiagReturnCode::OK;
        case Status::InvalidArgument:
            return DiagReturnCode::ISO_REQUEST_OUT_OF_RANGE;
        case Status::NotConfigured:
            return DiagReturnCode::ISO_CONDITIONS_NOT_CORRECT;
        case Status::RequestSequenceError:
            return DiagReturnCode::ISO_REQUEST_SEQUENCE_ERROR;
        case Status::RequestOutOfRange:
            return DiagReturnCode::ISO_REQUEST_OUT_OF_RANGE;
        case Status::WrongBlockSequenceCounter:
            return DiagReturnCode::ISO_WRONG_BLOCK_SEQUENCE_COUNTER;
        case Status::ProgrammingFailure:
            return DiagReturnCode::ISO_GENERAL_PROGRAMMING_FAILURE;
        case Status::InvalidLength:
            return DiagReturnCode::ISO_INVALID_FORMAT;
    }
    return DiagReturnCode::ISO_GENERAL_PROGRAMMING_FAILURE;
}

uint32_t readBigEndian(uint8_t const* const data, uint8_t const length)
{
    uint32_t value = 0U;
    for (uint8_t i = 0U; i < length; ++i)
    {
        value = (value << 8U) | data[i];
    }
    return value;
}
} // namespace

RequestDownload::RequestDownload()
: Service(
    ServiceId::REQUEST_DOWNLOAD,
    VARIABLE_REQUEST_LENGTH,
    RESPONSE_LENGTH,
    DiagSessionMask::getInstance() << DiagSession::PROGRAMMING_SESSION())
{}

DiagReturnCode::Type RequestDownload::process(
    IncomingDiagConnection& connection, uint8_t const* const request, uint16_t const requestLength)
{
    if (_session == nullptr)
    {
        return DiagReturnCode::ISO_CONDITIONS_NOT_CORRECT;
    }
    if (requestLength < 2U)
    {
        return DiagReturnCode::ISO_INVALID_FORMAT;
    }

    uint8_t const dataFormatIdentifier = request[0U];
    uint8_t const addressAndLengthFormat = request[1U];
    uint8_t const addressLength           = addressAndLengthFormat & 0x0FU;
    uint8_t const sizeLength              = (addressAndLengthFormat >> 4U) & 0x0FU;

    if ((addressLength < 1U) || (addressLength > 4U) || (sizeLength < 1U) || (sizeLength > 4U))
    {
        return DiagReturnCode::ISO_INVALID_FORMAT;
    }
    uint16_t const expectedLength
        = static_cast<uint16_t>(2U + addressLength + sizeLength);
    if (requestLength != expectedLength)
    {
        return DiagReturnCode::ISO_INVALID_FORMAT;
    }

    // 0x00 means neither compression nor encryption is applied.
    if (dataFormatIdentifier != 0U)
    {
        return DiagReturnCode::ISO_UPLOAD_DOWNLOAD_NOT_ACCEPTED;
    }

    uint32_t const memoryAddress = readBigEndian(&request[2U], addressLength);
    uint32_t const memorySize    = readBigEndian(&request[2U + addressLength], sizeLength);

    flashtransfer::FlashTransferSession::Status const status
        = _session->requestDownload(dataFormatIdentifier, memoryAddress, memorySize);
    if (status != flashtransfer::FlashTransferSession::Status::Ok)
    {
        return mapStatus(status);
    }

    PositiveResponse& response = connection.releaseRequestGetResponse();
    // lengthFormatIdentifier: the following maxNumberOfBlockLength is four bytes.
    (void)response.appendUint8(0x40U);
    (void)response.appendUint32(_session->getMaxBlockLength());
    (void)connection.sendPositiveResponseInternal(response.getLength(), *this);
    return DiagReturnCode::OK;
}

} // namespace uds
