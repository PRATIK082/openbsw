/********************************************************************************
 * Copyright (c) 2026 BMW AG
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include "uds/services/requesttransferexit/TransferExit.h"

#include "flashtransfer/FlashTransferSession.h"
#include "uds/connection/IncomingDiagConnectionMock.h"
#include "uds/session/DiagSessionManagerMock.h"
#include "uds/session/ProgrammingSession.h"

#include <transport/TransportMessageWithBuffer.h>

#include <gmock/gmock.h>

#include <cstdint>

namespace
{
using namespace ::testing;
using namespace ::transport::test;
using namespace ::uds;

class TestSink : public ::flashtransfer::IFlashSink
{
public:
    bool erase(uint32_t /* address */, uint32_t /* size */) override { return true; }

    bool write(uint32_t /* address */, uint8_t const* /* data */, uint32_t /* size */) override
    {
        return true;
    }

    bool flush() override
    {
        ++flushCount;
        return flushOk;
    }

    bool flushOk{true};
    uint32_t flushCount{0U};
};

class TransferExitTest : public ::testing::Test
{
public:
    TransferExitTest()
    : fTransferExit(), fIncomingDiagConnection(::async::CONTEXT_INVALID), fSessionManager()
    , fTransferSession(), fSink()
    {
        fTransferExit.setSession(&fTransferSession);
        fTransferSession.setSink(&fSink);
    }

    void SetUp() override
    {
        fTransferExit.setDefaultDiagSessionManager(fSessionManager);
        EXPECT_CALL(fSessionManager, getActiveSession())
            .WillRepeatedly(ReturnRef(DiagSession::PROGRAMMING_SESSION()));
        EXPECT_CALL(fSessionManager, acceptedJob(_, _, _, _))
            .WillRepeatedly(Return(DiagReturnCode::OK));
    }

    void startDownload(uint32_t size)
    {
        ASSERT_EQ(
            ::flashtransfer::FlashTransferSession::Status::Ok,
            fTransferSession.requestDownload(0U, 0x3000U, size));
    }

    void transferCompleteBlock()
    {
        uint8_t const data[] = {0x01U, 0x02U, 0x03U, 0x04U};
        ASSERT_EQ(
            ::flashtransfer::FlashTransferSession::Status::Ok,
            fTransferSession.transferData(1U, data, sizeof(data)));
    }

    DiagReturnCode::Type execute(uint8_t* request, size_t length)
    {
        TransportMessageWithBuffer pRequest(
            0xF1U, 0x10U, ::etl::span<uint8_t const>(request, length), 0U);
        fIncomingDiagConnection.requestMessage = pRequest.get();
        return fTransferExit.execute(fIncomingDiagConnection, request, static_cast<uint16_t>(length));
    }

protected:
    TransferExit fTransferExit;
    StrictMock<IncomingDiagConnectionMock> fIncomingDiagConnection;
    StrictMock<DiagSessionManagerMock> fSessionManager;
    ::flashtransfer::FlashTransferSession fTransferSession;
    TestSink fSink;
};

TEST_F(TransferExitTest, execute_closes_complete_download)
{
    startDownload(4U);
    transferCompleteBlock();
    uint8_t request[] = {0x37U};

    EXPECT_EQ(DiagReturnCode::OK, execute(request, sizeof(request)));
    EXPECT_FALSE(fTransferSession.isActive());
    EXPECT_EQ(1U, fSink.flushCount);
}

TEST_F(TransferExitTest, execute_accepts_optional_transfer_request_parameter_record)
{
    startDownload(4U);
    transferCompleteBlock();
    uint8_t request[] = {0x37U, 0x00U, 0x01U};

    EXPECT_EQ(DiagReturnCode::OK, execute(request, sizeof(request)));
    EXPECT_FALSE(fTransferSession.isActive());
}

TEST_F(TransferExitTest, execute_requires_complete_transfer)
{
    startDownload(4U);
    uint8_t request[] = {0x37U};

    EXPECT_EQ(DiagReturnCode::ISO_REQUEST_SEQUENCE_ERROR, execute(request, sizeof(request)));
    EXPECT_TRUE(fTransferSession.isActive());
}

TEST_F(TransferExitTest, execute_requires_an_active_download)
{
    uint8_t request[] = {0x37U};

    EXPECT_EQ(DiagReturnCode::ISO_REQUEST_SEQUENCE_ERROR, execute(request, sizeof(request)));
}

TEST_F(TransferExitTest, execute_reports_flush_failure)
{
    startDownload(4U);
    transferCompleteBlock();
    fSink.flushOk     = false;
    uint8_t request[] = {0x37U};

    EXPECT_EQ(DiagReturnCode::ISO_GENERAL_PROGRAMMING_FAILURE, execute(request, sizeof(request)));
    EXPECT_TRUE(fTransferSession.isActive());
}

TEST_F(TransferExitTest, execute_requires_a_bound_session)
{
    fTransferExit.setSession(nullptr);
    uint8_t request[] = {0x37U};

    EXPECT_EQ(DiagReturnCode::ISO_CONDITIONS_NOT_CORRECT, execute(request, sizeof(request)));
}

} // namespace
