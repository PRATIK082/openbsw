/********************************************************************************
 * Copyright (c) 2026 BMW AG
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include "uds/services/transferdata/TransferData.h"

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
} // namespace

TransferData::TransferData()
: Service(
    ServiceId::TRANSFER_DATA,
    VARIABLE_REQUEST_LENGTH,
    RESPONSE_LENGTH,
    DiagSessionMask::getInstance() << DiagSession::PROGRAMMING_SESSION())
{}

DiagReturnCode::Type TransferData::process(
    IncomingDiagConnection& connection, uint8_t const* const request, uint16_t const requestLength)
{
    if (_session == nullptr)
    {
        return DiagReturnCode::ISO_CONDITIONS_NOT_CORRECT;
    }
    // blockSequenceCounter and at least one data byte are required.
    if (requestLength < 2U)
    {
        return DiagReturnCode::ISO_INVALID_FORMAT;
    }

    uint8_t const blockSequenceCounter = request[0U];
    flashtransfer::FlashTransferSession::Status const status = _session->transferData(
        blockSequenceCounter,
        &request[1U],
        static_cast<uint16_t>(requestLength - 1U));
    if (status != flashtransfer::FlashTransferSession::Status::Ok)
    {
        return mapStatus(status);
    }

    PositiveResponse& response = connection.releaseRequestGetResponse();
    (void)response.appendUint8(blockSequenceCounter);
    (void)connection.sendPositiveResponseInternal(response.getLength(), *this);
    return DiagReturnCode::OK;
}

} // namespace uds
