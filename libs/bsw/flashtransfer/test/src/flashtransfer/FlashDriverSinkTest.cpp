/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

/**
 * Integration tests for the FlashTransferSession -> FlashDriverSink ->
 * IFlashDriver download path (UDS 0x34/0x36/0x37 backend binding).
 */
#include "bsp/flash/FlashDriverMock.h"
#include "flashtransfer/FlashDriverSink.h"
#include "flashtransfer/FlashTransferSession.h"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

namespace
{
using namespace ::testing;
using namespace ::flashtransfer;

/// Minimal in-memory NOR flash double used to verify programmed contents.
class InMemoryFlashDriver : public ::flash::IFlashDriver
{
public:
    explicit InMemoryFlashDriver(uint32_t size) : _memory(size, ERASED_BYTE) {}

    FlashOperationStatus read(uint32_t source, uint8_t* destination, uint32_t size) override
    {
        if ((source + size) > _memory.size())
        {
            return FLASH_OP_FAILED;
        }
        for (uint32_t i = 0U; i < size; ++i)
        {
            destination[i] = _memory[source + i];
        }
        return FLASH_OP_SUCCESSFUL;
    }

    FlashOperationStatus write(uint32_t destination, uint8_t const* source, uint32_t size) override
    {
        if ((destination + size) > _memory.size())
        {
            return FLASH_OP_FAILED;
        }
        for (uint32_t i = 0U; i < size; ++i)
        {
            _memory[destination + i] = source[i];
        }
        return FLASH_OP_SUCCESSFUL;
    }

    FlashOperationStatus erase(uint32_t address, uint32_t size) override
    {
        if ((address + size) > _memory.size())
        {
            return FLASH_OP_FAILED;
        }
        for (uint32_t i = 0U; i < size; ++i)
        {
            _memory[address + i] = ERASED_BYTE;
        }
        return FLASH_OP_SUCCESSFUL;
    }

    FlashOperationStatus flush() override { return FLASH_OP_SUCCESSFUL; }

    FlashOperationStatus getBlockSize(uint32_t /* blockStartAddress */, uint32_t& blockSize) override
    {
        blockSize = static_cast<uint32_t>(_memory.size());
        return FLASH_OP_SUCCESSFUL;
    }

    uint8_t at(uint32_t address) const { return _memory[address]; }

private:
    static constexpr uint8_t ERASED_BYTE = 0xFFU;

    std::vector<uint8_t> _memory;
};

class FlashDriverSinkTest : public ::testing::Test
{
public:
    FlashDriverSinkTest() : fDriver(16U), fSink(fDriver), fSession() { fSession.setSink(&fSink); }

protected:
    InMemoryFlashDriver fDriver;
    FlashDriverSink fSink;
    FlashTransferSession fSession;
};

/**
 * \desc: A complete download started via requestDownload, written block-wise
 * \desc: via transferData and closed via transferExit reaches the flash driver.
 */
TEST_F(FlashDriverSinkTest, download_programs_flash_driver)
{
    uint8_t const block1[] = {0x11U, 0x22U, 0x33U, 0x44U};
    uint8_t const block2[] = {0x55U, 0x66U, 0x77U, 0x88U};

    ASSERT_EQ(FlashTransferSession::Status::Ok, fSession.requestDownload(0U, 4U, 8U));
    ASSERT_EQ(FlashTransferSession::Status::Ok, fSession.transferData(1U, block1, sizeof(block1)));
    ASSERT_EQ(FlashTransferSession::Status::Ok, fSession.transferData(2U, block2, sizeof(block2)));
    ASSERT_EQ(8U, fSession.getTransferredSize());
    ASSERT_EQ(FlashTransferSession::Status::Ok, fSession.transferExit());

    EXPECT_FALSE(fSession.isActive());
    EXPECT_EQ(0x11U, fDriver.at(4U));
    EXPECT_EQ(0x44U, fDriver.at(7U));
    EXPECT_EQ(0x55U, fDriver.at(8U));
    EXPECT_EQ(0x88U, fDriver.at(11U));
    // Bytes outside the downloaded range stay erased.
    EXPECT_EQ(0xFFU, fDriver.at(3U));
    EXPECT_EQ(0xFFU, fDriver.at(12U));
}

/**
 * \desc: An erase failure in the driver is reported as a programming failure
 * \desc: and no download is started.
 */
TEST_F(FlashDriverSinkTest, erase_failure_is_reported)
{
    ::flash::FlashDriverMock driver;
    FlashDriverSink sink(driver);
    FlashTransferSession session;
    session.setSink(&sink);

    EXPECT_CALL(driver, erase(0x10U, 4U))
        .WillOnce(Return(::flash::IFlashDriver::FLASH_OP_FAILED));

    EXPECT_EQ(FlashTransferSession::Status::ProgrammingFailure, session.requestDownload(0U, 0x10U, 4U));
    EXPECT_FALSE(session.isActive());
}

/**
 * \desc: A write failure in the driver is reported as a programming failure
 * \desc: and the transferred size does not advance.
 */
TEST_F(FlashDriverSinkTest, write_failure_is_reported)
{
    ::flash::FlashDriverMock driver;
    FlashDriverSink sink(driver);
    FlashTransferSession session;
    session.setSink(&sink);

    uint8_t const block[] = {0xAAU, 0xBBU};

    EXPECT_CALL(driver, erase(_, _)).WillOnce(Return(::flash::IFlashDriver::FLASH_OP_SUCCESSFUL));
    EXPECT_CALL(driver, write(0U, _, 2U)).WillOnce(Return(::flash::IFlashDriver::FLASH_OP_FAILED));

    ASSERT_EQ(FlashTransferSession::Status::Ok, session.requestDownload(0U, 0U, 2U));
    EXPECT_EQ(FlashTransferSession::Status::ProgrammingFailure, session.transferData(1U, block, sizeof(block)));
    EXPECT_EQ(0U, session.getTransferredSize());
}

/**
 * \desc: A flush failure in the driver is reported as a programming failure
 * \desc: and the session stays active.
 */
TEST_F(FlashDriverSinkTest, flush_failure_is_reported)
{
    ::flash::FlashDriverMock driver;
    FlashDriverSink sink(driver);
    FlashTransferSession session;
    session.setSink(&sink);

    uint8_t const block[] = {0xAAU};

    EXPECT_CALL(driver, erase(_, _)).WillOnce(Return(::flash::IFlashDriver::FLASH_OP_SUCCESSFUL));
    EXPECT_CALL(driver, write(_, _, _)).WillOnce(Return(::flash::IFlashDriver::FLASH_OP_SUCCESSFUL));
    EXPECT_CALL(driver, flush()).WillOnce(Return(::flash::IFlashDriver::FLASH_OP_FAILED));

    ASSERT_EQ(FlashTransferSession::Status::Ok, session.requestDownload(0U, 0U, 1U));
    ASSERT_EQ(FlashTransferSession::Status::Ok, session.transferData(1U, block, sizeof(block)));
    EXPECT_EQ(FlashTransferSession::Status::ProgrammingFailure, session.transferExit());
    EXPECT_TRUE(session.isActive());
}

} // namespace
