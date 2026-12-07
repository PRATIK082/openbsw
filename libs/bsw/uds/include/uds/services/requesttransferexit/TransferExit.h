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
 * UDS service RequestTransferExit (0x37).
 *
 * Closes a download started with RequestDownload after all bytes were
 * transferred. An optional transfer request parameter record is accepted and
 * ignored.
 *
 * \req SYS-UDS-005 Flash download via UDS 0x34/0x36/0x37.
 * \trace TEST: TransferExitTest (libs/bsw/uds/test)
 */
class TransferExit : public Service
{
public:
    explicit TransferExit();

    void setSession(flashtransfer::FlashTransferSession* session) { _session = session; }
    flashtransfer::FlashTransferSession* getSession() const { return _session; }

private:
    flashtransfer::FlashTransferSession* _session{nullptr};

    DiagReturnCode::Type process(
        IncomingDiagConnection& connection,
        uint8_t const* request,
        uint16_t requestLength) override;
};

} // namespace uds
