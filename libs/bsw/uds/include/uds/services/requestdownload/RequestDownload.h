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
 * UDS service RequestDownload (0x34).
 *
 * Starts a flash download in the programming session. The data format
 * identifier must be 0x00 (no compression, no encryption). The response
 * reports the maximum number of bytes of a TransferData request including
 * the service identifier and block sequence counter.
 *
 * \req SYS-UDS-005 Flash download via UDS 0x34/0x36/0x37.
 * \trace TEST: RequestDownloadTest (libs/bsw/uds/test)
 */
class RequestDownload : public Service
{
public:
    explicit RequestDownload();

    void setSession(flashtransfer::FlashTransferSession* session) { _session = session; }
    flashtransfer::FlashTransferSession* getSession() const { return _session; }

private:
    flashtransfer::FlashTransferSession* _session{nullptr};

    static uint8_t const RESPONSE_LENGTH = 5U;

    DiagReturnCode::Type process(
        IncomingDiagConnection& connection,
        uint8_t const* request,
        uint16_t requestLength) override;
};

} // namespace uds
