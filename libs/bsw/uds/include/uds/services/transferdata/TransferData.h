/********************************************************************************
 * Copyright (c) 2026 BMW AG
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#pragma once

#include "uds/base/Service.h"

namespace flashtransfer
{
class FlashTransferSession;
} // namespace flashtransfer

namespace uds
{
/**
 * UDS service TransferData (0x36).
 *
 * Transfers one consecutive block of a download started with
 * RequestDownload. The block sequence counter is validated against the
 * session and echoed in the positive response.
 *
 * \req SYS-UDS-005 Flash download via UDS 0x34/0x36/0x37.
 * \trace TEST: TransferDataTest (libs/bsw/uds/test)
 */
class TransferData : public Service
{
public:
    explicit TransferData();

    void setSession(flashtransfer::FlashTransferSession* session) { _session = session; }
    flashtransfer::FlashTransferSession* getSession() const { return _session; }

private:
    flashtransfer::FlashTransferSession* _session{nullptr};

    static uint8_t const RESPONSE_LENGTH = 1U;

    DiagReturnCode::Type process(
        IncomingDiagConnection& connection,
        uint8_t const* request,
        uint16_t requestLength) override;
};

} // namespace uds
