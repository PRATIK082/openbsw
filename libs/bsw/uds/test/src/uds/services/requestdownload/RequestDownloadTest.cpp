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
#include "uds/connection/IncomingDiagConnectionMock.h"
#include "uds/session/ApplicationDefaultSession.h"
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
    bool erase(uint32_t address, uint32_t size) override
    {
        eraseAddress = address;
        eraseSize    = size;
        return true;
    }

    bool write(uint32_t /* address */, uint8_t const* /* data */, uint32_t /* size */) override
    {
        return true;
    }

    uint32_t eraseAddress{0U};
    uint32_t eraseSize{0U};
};

class RequestDownloadTest : public ::testing::Test
{
public:
    RequestDownloadTest()
    : fRequestDownload(), fIncomingDiagConnection(::async::CONTEXT_INVALID), fSessionManager()
    , fTransferSession(), fSink()
    {
        fRequestDownload.setSession(&fTransferSession);
        fTransferSession.setSink(&fSink);
    }

    void SetUp() override
    {
        fRequestDownload.setDefaultDiagSessionManager(fSessionManager);
        EXPECT_CALL(fSessionManager, getActiveSession())
            .WillRepeatedly(ReturnRef(DiagSession::PROGRAMMING_SESSION()));
        EXPECT_CALL(fSessionManager, acceptedJob(_, _, _, _))
            .WillRepeatedly(Return(DiagReturnCode::OK));
    }

    DiagReturnCode::Type execute(uint8_t* request, size_t length)
    {
        // A realistic transport buffer is required: with maxSize 0 the response
        // length check in AbstractDiagJob::execute() would mask request format
        // errors with ISO_RESPONSE_TOO_LONG.
        TransportMessageWithBuffer pRequest(
            0xF1U, 0x10U, ::etl::span<uint8_t const>(request, length), 64U);
        fIncomingDiagConnection.requestMessage = pRequest.get();
        return fRequestDownload.execute(
            fIncomingDiagConnection, request, static_cast<uint16_t>(length));
    }

protected:
    RequestDownload fRequestDownload;
    StrictMock<IncomingDiagConnectionMock> fIncomingDiagConnection;
    StrictMock<DiagSessionManagerMock> fSessionManager;
    ::flashtransfer::FlashTransferSession fTransferSession;
    TestSink fSink;
};

TEST_F(RequestDownloadTest, execute_starts_download_and_erases_target_range)
{
    uint8_t request[] = {
        0x34U, // RequestDownload SID
        0x00U, // dataFormatIdentifier: no compression, no encryption
        0x12U, // addressAndLengthFormatIdentifier: 2 address bytes, 1 size byte
        0x10U, // memoryAddress high byte
        0x00U, // memoryAddress low byte
        0x08U  // memorySize
    };

    EXPECT_EQ(DiagReturnCode::OK, execute(request, sizeof(request)));
    EXPECT_TRUE(fTransferSession.isActive());
    EXPECT_EQ(0x1000U, fSink.eraseAddress);
    EXPECT_EQ(8U, fSink.eraseSize);
    EXPECT_EQ(8U, fTransferSession.getTotalSize());
}

TEST_F(RequestDownloadTest, execute_rejects_unsupported_data_format)
{
    uint8_t request[] = {
        0x34U, 0x01U, 0x12U, 0x10U, 0x00U, 0x08U};

    EXPECT_EQ(
        DiagReturnCode::ISO_UPLOAD_DOWNLOAD_NOT_ACCEPTED, execute(request, sizeof(request)));
    EXPECT_FALSE(fTransferSession.isActive());
}

TEST_F(RequestDownloadTest, execute_rejects_invalid_address_and_length_format)
{
    uint8_t request[] = {0x34U, 0x00U, 0x00U, 0x10U};

    EXPECT_EQ(DiagReturnCode::ISO_INVALID_FORMAT, execute(request, sizeof(request)));
    EXPECT_FALSE(fTransferSession.isActive());
}

TEST_F(RequestDownloadTest, execute_rejects_invalid_length)
{
    uint8_t request[] = {0x34U, 0x00U};

    EXPECT_EQ(DiagReturnCode::ISO_INVALID_FORMAT, execute(request, sizeof(request)));
    EXPECT_FALSE(fTransferSession.isActive());
}

TEST_F(RequestDownloadTest, execute_rejects_zero_size)
{
    uint8_t request[] = {0x34U, 0x00U, 0x12U, 0x10U, 0x00U, 0x00U};

    EXPECT_EQ(DiagReturnCode::ISO_REQUEST_OUT_OF_RANGE, execute(request, sizeof(request)));
    EXPECT_FALSE(fTransferSession.isActive());
}

TEST_F(RequestDownloadTest, execute_rejects_address_overflow)
{
    uint8_t request[] = {
        0x34U, 0x00U, 0x44U, 0xFFU, 0xFFU, 0xFFU, 0xFCU, 0x00U, 0x00U, 0x00U, 0x04U};

    EXPECT_EQ(DiagReturnCode::ISO_REQUEST_OUT_OF_RANGE, execute(request, sizeof(request)));
    EXPECT_FALSE(fTransferSession.isActive());
}

TEST_F(RequestDownloadTest, execute_requires_programming_session)
{
    EXPECT_CALL(fSessionManager, getActiveSession())
        .WillRepeatedly(ReturnRef(DiagSession::APPLICATION_DEFAULT_SESSION()));
    uint8_t request[] = {0x34U, 0x00U, 0x11U, 0x10U, 0x08U};

    EXPECT_EQ(
        DiagReturnCode::ISO_SERVICE_NOT_SUPPORTED_IN_ACTIVE_SESSION,
        execute(request, sizeof(request)));
    EXPECT_FALSE(fTransferSession.isActive());
}

TEST_F(RequestDownloadTest, execute_requires_a_bound_session)
{
    fRequestDownload.setSession(nullptr);
    uint8_t request[] = {0x34U, 0x00U, 0x12U, 0x10U, 0x00U, 0x08U};

    EXPECT_EQ(DiagReturnCode::ISO_CONDITIONS_NOT_CORRECT, execute(request, sizeof(request)));
}

} // namespace
