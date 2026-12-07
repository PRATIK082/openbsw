/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <flashtransfer/FlashTransferSession.h>

#include <gtest/gtest.h>

#include <cstdint>
#include <map>

namespace
{

using flashtransfer::FlashTransferSession;

class FakeSink : public flashtransfer::IFlashSink
{
public:
    bool erase(uint32_t address, uint32_t size) override
    {
        eraseAddress = address;
        eraseSize    = size;
        if (eraseOk)
        {
            image.clear();
        }
        return eraseOk;
    }

    bool write(uint32_t address, uint8_t const* data, uint32_t size) override
    {
        lastWriteAddress = address;
        lastWriteSize    = size;
        if (!writeOk)
        {
            return false;
        }
        for (uint32_t i = 0U; i < size; ++i)
        {
            image[address + i] = data[i];
        }
        return true;
    }

    bool flush() override
    {
        ++flushCount;
        return flushOk;
    }

    bool eraseOk{true};
    bool writeOk{true};
    bool flushOk{true};
    uint32_t eraseAddress{0U};
    uint32_t eraseSize{0U};
    uint32_t lastWriteAddress{0U};
    uint32_t lastWriteSize{0U};
    uint32_t flushCount{0U};
    std::map<uint32_t, uint8_t> image;
};

class ProgressRecorder
{
public:
    void onProgress(uint32_t transferred, uint32_t total)
    {
        lastTransferred = transferred;
        lastTotal       = total;
        ++calls;
    }

    uint32_t lastTransferred{0U};
    uint32_t lastTotal{0U};
    uint32_t calls{0U};
};

class FlashTransferSessionTest : public ::testing::Test
{
protected:
    void SetUp() override { session.setSink(&sink); }

    FlashTransferSession session;
    FakeSink sink;
};

TEST_F(FlashTransferSessionTest, requestDownloadErasesTargetRange)
{
    EXPECT_EQ(
        FlashTransferSession::Status::Ok,
        session.requestDownload(0U, 0x1000U, 8U));

    EXPECT_TRUE(session.isActive());
    EXPECT_EQ(0x1000U, sink.eraseAddress);
    EXPECT_EQ(8U, sink.eraseSize);
    EXPECT_EQ(0U, session.getTransferredSize());
    EXPECT_EQ(8U, session.getTotalSize());
}

TEST_F(FlashTransferSessionTest, requestDownloadRejectsSecondDownload)
{
    ASSERT_EQ(
        FlashTransferSession::Status::Ok,
        session.requestDownload(0U, 0x1000U, 8U));

    EXPECT_EQ(
        FlashTransferSession::Status::RequestSequenceError,
        session.requestDownload(0U, 0x2000U, 8U));
}

TEST_F(FlashTransferSessionTest, requestDownloadRejectsInvalidArguments)
{
    EXPECT_EQ(
        FlashTransferSession::Status::InvalidArgument,
        session.requestDownload(0x01U, 0x1000U, 8U));
    EXPECT_EQ(
        FlashTransferSession::Status::RequestOutOfRange,
        session.requestDownload(0U, 0x1000U, 0U));
    EXPECT_EQ(
        FlashTransferSession::Status::RequestOutOfRange,
        session.requestDownload(0U, 0xFFFFFFFCU, 4U));
}

TEST_F(FlashTransferSessionTest, requestDownloadRequiresSink)
{
    session.setSink(nullptr);
    EXPECT_EQ(
        FlashTransferSession::Status::NotConfigured,
        session.requestDownload(0U, 0x1000U, 8U));
}

TEST_F(FlashTransferSessionTest, requestDownloadReportsEraseFailure)
{
    sink.eraseOk = false;
    EXPECT_EQ(
        FlashTransferSession::Status::ProgrammingFailure,
        session.requestDownload(0U, 0x1000U, 8U));
    EXPECT_FALSE(session.isActive());
}

TEST_F(FlashTransferSessionTest, transferDataWritesBlocksAndReportsProgress)
{
    ProgressRecorder recorder;
    session.setProgressCallback(
        ::etl::delegate<void(uint32_t, uint32_t)>::create<
            ProgressRecorder,
            &ProgressRecorder::onProgress>(recorder));
    ASSERT_EQ(
        FlashTransferSession::Status::Ok,
        session.requestDownload(0U, 0x1000U, 8U));

    uint8_t const firstBlock[] = {0xAAU, 0xBBU, 0xCCU, 0xDDU};
    EXPECT_EQ(
        FlashTransferSession::Status::Ok,
        session.transferData(1U, firstBlock, sizeof(firstBlock)));
    EXPECT_EQ(4U, session.getTransferredSize());
    EXPECT_EQ(0x1000U, sink.lastWriteAddress);
    EXPECT_EQ(4U, sink.lastWriteSize);
    EXPECT_EQ(0xAAU, sink.image[0x1000U]);
    EXPECT_EQ(4U, recorder.lastTransferred);
    EXPECT_EQ(8U, recorder.lastTotal);
    EXPECT_EQ(1U, recorder.calls);

    uint8_t const secondBlock[] = {0x11U, 0x22U, 0x33U, 0x44U};
    EXPECT_EQ(
        FlashTransferSession::Status::Ok,
        session.transferData(2U, secondBlock, sizeof(secondBlock)));
    EXPECT_EQ(8U, session.getTransferredSize());
    EXPECT_EQ(0x1004U, sink.lastWriteAddress);
    EXPECT_EQ(8U, recorder.lastTransferred);
    EXPECT_EQ(2U, recorder.calls);
}

TEST_F(FlashTransferSessionTest, transferDataRejectsWrongSequenceCounter)
{
    ASSERT_EQ(
        FlashTransferSession::Status::Ok,
        session.requestDownload(0U, 0x1000U, 8U));
    uint8_t const block[] = {0x01U};

    EXPECT_EQ(
        FlashTransferSession::Status::WrongBlockSequenceCounter,
        session.transferData(2U, block, sizeof(block)));
    EXPECT_EQ(0U, session.getTransferredSize());

    EXPECT_EQ(
        FlashTransferSession::Status::Ok,
        session.transferData(1U, block, sizeof(block)));
}

TEST_F(FlashTransferSessionTest, transferDataRejectsTooLargeAndOutOfRangeBlocks)
{
    session.setMaxBlockLength(6U);
    ASSERT_EQ(
        FlashTransferSession::Status::Ok,
        session.requestDownload(0U, 0x1000U, 3U));

    uint8_t const tooLarge[] = {0x01U, 0x02U, 0x03U, 0x04U, 0x05U};
    EXPECT_EQ(
        FlashTransferSession::Status::InvalidLength,
        session.transferData(1U, tooLarge, sizeof(tooLarge)));

    uint8_t const tooMuchData[] = {0x01U, 0x02U, 0x03U, 0x04U};
    EXPECT_EQ(
        FlashTransferSession::Status::RequestOutOfRange,
        session.transferData(1U, tooMuchData, sizeof(tooMuchData)));

    EXPECT_EQ(
        FlashTransferSession::Status::InvalidLength,
        session.transferData(1U, nullptr, 0U));
}

TEST_F(FlashTransferSessionTest, transferDataReportsWriteFailure)
{
    ASSERT_EQ(
        FlashTransferSession::Status::Ok,
        session.requestDownload(0U, 0x1000U, 4U));
    sink.writeOk        = false;
    uint8_t const block[] = {0x01U, 0x02U};

    EXPECT_EQ(
        FlashTransferSession::Status::ProgrammingFailure,
        session.transferData(1U, block, sizeof(block)));
    EXPECT_EQ(0U, session.getTransferredSize());

    sink.writeOk = true;
    EXPECT_EQ(
        FlashTransferSession::Status::Ok,
        session.transferData(1U, block, sizeof(block)));
}

TEST_F(FlashTransferSessionTest, transferExitRequiresCompleteTransfer)
{
    ASSERT_EQ(
        FlashTransferSession::Status::Ok,
        session.requestDownload(0U, 0x1000U, 4U));
    EXPECT_EQ(FlashTransferSession::Status::RequestSequenceError, session.transferExit());
    EXPECT_TRUE(session.isActive());

    uint8_t const block[] = {0x01U, 0x02U, 0x03U, 0x04U};
    ASSERT_EQ(
        FlashTransferSession::Status::Ok,
        session.transferData(1U, block, sizeof(block)));
    EXPECT_EQ(FlashTransferSession::Status::Ok, session.transferExit());
    EXPECT_FALSE(session.isActive());
    EXPECT_EQ(1U, sink.flushCount);
}

TEST_F(FlashTransferSessionTest, transferExitReportsFlushFailure)
{
    ASSERT_EQ(
        FlashTransferSession::Status::Ok,
        session.requestDownload(0U, 0x1000U, 1U));
    uint8_t const block[] = {0x01U};
    ASSERT_EQ(
        FlashTransferSession::Status::Ok,
        session.transferData(1U, block, sizeof(block)));

    sink.flushOk = false;
    EXPECT_EQ(FlashTransferSession::Status::ProgrammingFailure, session.transferExit());
    EXPECT_TRUE(session.isActive());
}

TEST_F(FlashTransferSessionTest, transferDataAndExitRequireActiveDownload)
{
    uint8_t const block[] = {0x01U};
    EXPECT_EQ(
        FlashTransferSession::Status::RequestSequenceError,
        session.transferData(1U, block, sizeof(block)));
    EXPECT_EQ(FlashTransferSession::Status::RequestSequenceError, session.transferExit());
}

TEST_F(FlashTransferSessionTest, resetClearsSessionState)
{
    ASSERT_EQ(
        FlashTransferSession::Status::Ok,
        session.requestDownload(0U, 0x1000U, 4U));
    session.reset();

    EXPECT_FALSE(session.isActive());
    EXPECT_EQ(0U, session.getTransferredSize());
    EXPECT_EQ(0U, session.getTotalSize());
}

} // namespace
