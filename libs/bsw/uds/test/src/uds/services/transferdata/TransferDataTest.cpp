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

    bool write(uint32_t address, uint8_t const* /* data */, uint32_t size) override
    {
        lastWriteAddress = address;
        lastWriteSize    = size;
        return writeOk;
    }

    bool writeOk{true};
    uint32_t lastWriteAddress{0U};
    uint32_t lastWriteSize{0U};
};

class TransferDataTest : public ::testing::Test
{
public:
    TransferDataTest()
    : fTransferData(), fIncomingDiagConnection(::async::CONTEXT_INVALID), fSessionManager()
    , fTransferSession(), fSink()
    {
        fTransferData.setSession(&fTransferSession);
        fTransferSession.setSink(&fSink);
    }

    void SetUp() override
    {
        fTransferData.setDefaultDiagSessionManager(fSessionManager);
        EXPECT_CALL(fSessionManager, getActiveSession())
            .WillRepeatedly(ReturnRef(DiagSession::PROGRAMMING_SESSION()));
        EXPECT_CALL(fSessionManager, acceptedJob(_, _, _, _))
            .WillRepeatedly(Return(DiagReturnCode::OK));
    }

    void startDownload(uint32_t size)
    {
        ASSERT_EQ(
            ::flashtransfer::FlashTransferSession::Status::Ok,
            fTransferSession.requestDownload(0U, 0x2000U, size));
    }

    DiagReturnCode::Type execute(uint8_t* request, size_t length)
    {
        // A realistic transport buffer is required: with maxSize 0 the response
        // length check in AbstractDiagJob::execute() would mask request format
        // errors with ISO_RESPONSE_TOO_LONG.
        TransportMessageWithBuffer pRequest(
            0xF1U, 0x10U, ::etl::span<uint8_t const>(request, length), 64U);
        fIncomingDiagConnection.requestMessage = pRequest.get();
        return fTransferData.execute(fIncomingDiagConnection, request, static_cast<uint16_t>(length));
    }

protected:
    TransferData fTransferData;
    StrictMock<IncomingDiagConnectionMock> fIncomingDiagConnection;
    StrictMock<DiagSessionManagerMock> fSessionManager;
    ::flashtransfer::FlashTransferSession fTransferSession;
    TestSink fSink;
};

TEST_F(TransferDataTest, execute_writes_block)
{
    startDownload(4U);
    uint8_t request[] = {
        0x36U, // TransferData SID
        0x01U, // blockSequenceCounter
        0xAAU,
        0xBBU,
        0xCCU,
        0xDDU};

    EXPECT_EQ(DiagReturnCode::OK, execute(request, sizeof(request)));
    EXPECT_EQ(4U, fTransferSession.getTransferredSize());
    EXPECT_EQ(0x2000U, fSink.lastWriteAddress);
    EXPECT_EQ(4U, fSink.lastWriteSize);
}

TEST_F(TransferDataTest, execute_rejects_wrong_block_sequence_counter)
{
    startDownload(4U);
    uint8_t request[] = {0x36U, 0x02U, 0xAAU, 0xBBU, 0xCCU, 0xDDU};

    EXPECT_EQ(
        DiagReturnCode::ISO_WRONG_BLOCK_SEQUENCE_COUNTER, execute(request, sizeof(request)));
    EXPECT_EQ(0U, fTransferSession.getTransferredSize());
}

TEST_F(TransferDataTest, execute_requires_an_active_download)
{
    uint8_t request[] = {0x36U, 0x01U, 0xAAU};

    EXPECT_EQ(DiagReturnCode::ISO_REQUEST_SEQUENCE_ERROR, execute(request, sizeof(request)));
}

TEST_F(TransferDataTest, execute_rejects_missing_data)
{
    startDownload(4U);
    uint8_t request[] = {0x36U};

    EXPECT_EQ(DiagReturnCode::ISO_INVALID_FORMAT, execute(request, sizeof(request)));
    EXPECT_EQ(0U, fTransferSession.getTransferredSize());
}

TEST_F(TransferDataTest, execute_reports_write_failure)
{
    startDownload(4U);
    fSink.writeOk     = false;
    uint8_t request[] = {0x36U, 0x01U, 0xAAU, 0xBBU};

    EXPECT_EQ(DiagReturnCode::ISO_GENERAL_PROGRAMMING_FAILURE, execute(request, sizeof(request)));
    EXPECT_EQ(0U, fTransferSession.getTransferredSize());
}

TEST_F(TransferDataTest, execute_requires_a_configured_sink)
{
    startDownload(4U);
    fTransferSession.setSink(nullptr);
    uint8_t request[] = {0x36U, 0x01U, 0xAAU, 0xBBU};

    EXPECT_EQ(DiagReturnCode::ISO_CONDITIONS_NOT_CORRECT, execute(request, sizeof(request)));
}

TEST_F(TransferDataTest, execute_requires_a_bound_session)
{
    fTransferData.setSession(nullptr);
    uint8_t request[] = {0x36U, 0x01U, 0xAAU, 0xBBU};

    EXPECT_EQ(DiagReturnCode::ISO_CONDITIONS_NOT_CORRECT, execute(request, sizeof(request)));
}

} // namespace
