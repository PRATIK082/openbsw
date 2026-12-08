/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include "flash/FlashConfiguration.h"
#include "flash/PosixFlashDriver.h"

#include <persistence/FlashWearStore.h>

#include <gtest/gtest.h>

#include <array>
#include <cstdint>

namespace
{

using namespace ::testing;

TEST(PosixFlashDriverTest, WriteReadEraseRoundTrip)
{
    ::flash::PosixFlashDriver driver;
    driver.init();

    std::array<uint8_t, 4U> const written{0x01U, 0x02U, 0x03U, 0x04U};
    std::array<uint8_t, 4U> read{};

    EXPECT_EQ(
        ::flash::IFlashDriver::FLASH_OP_SUCCESSFUL,
        driver.write(16U, written.data(), static_cast<uint32_t>(written.size())));
    EXPECT_EQ(
        ::flash::IFlashDriver::FLASH_OP_SUCCESSFUL,
        driver.read(16U, read.data(), static_cast<uint32_t>(read.size())));
    EXPECT_EQ(written, read);

    EXPECT_EQ(
        ::flash::IFlashDriver::FLASH_OP_SUCCESSFUL,
        driver.erase(0U, ::flash::POSIX_FLASH_BLOCK_SIZE));
    EXPECT_EQ(
        ::flash::IFlashDriver::FLASH_OP_SUCCESSFUL,
        driver.read(16U, read.data(), static_cast<uint32_t>(read.size())));
    EXPECT_EQ((std::array<uint8_t, 4U>{0xFFU, 0xFFU, 0xFFU, 0xFFU}), read);
}

TEST(PosixFlashDriverTest, RejectsInvalidAccess)
{
    ::flash::PosixFlashDriver driver;
    driver.init();

    uint8_t byte = 0U;
    EXPECT_EQ(
        ::flash::IFlashDriver::FLASH_OP_FAILED, driver.read(0U, nullptr, 1U));
    EXPECT_EQ(
        ::flash::IFlashDriver::FLASH_OP_FAILED,
        driver.read(driver.getSize(), &byte, 1U));
    EXPECT_EQ(
        ::flash::IFlashDriver::FLASH_OP_FAILED, driver.write(0U, nullptr, 1U));
    EXPECT_EQ(
        ::flash::IFlashDriver::FLASH_OP_FAILED,
        driver.write(driver.getSize() - 1U, &byte, 2U));
    EXPECT_EQ(
        ::flash::IFlashDriver::FLASH_OP_FAILED,
        driver.erase(driver.getSize(), 1U));
}

TEST(PosixFlashDriverTest, ReportsBlockSize)
{
    ::flash::PosixFlashDriver driver;
    driver.init();

    uint32_t blockSize = 0U;
    EXPECT_EQ(
        ::flash::IFlashDriver::FLASH_OP_SUCCESSFUL, driver.getBlockSize(0U, blockSize));
    EXPECT_EQ(::flash::POSIX_FLASH_BLOCK_SIZE, blockSize);

    EXPECT_EQ(
        ::flash::IFlashDriver::FLASH_OP_FAILED, driver.getBlockSize(1U, blockSize));
    EXPECT_EQ(0U, blockSize);

    EXPECT_EQ(
        ::flash::IFlashDriver::FLASH_OP_FAILED,
        driver.getBlockSize(driver.getSize(), blockSize));
}

TEST(PosixFlashDriverTest, BindsToFlashWearStore)
{
    ::flash::PosixFlashDriver driver;
    driver.init();

    ::persistence::FlashWearStore store(4U, 1024U);
    store.setFlashDriver(&driver);
    ASSERT_TRUE(store.hasFlashDriver());
    ASSERT_TRUE(store.init());

    std::array<uint8_t, 5U> const written{0x10U, 0x20U, 0x30U, 0x40U, 0x50U};
    std::array<uint8_t, 5U> read{};

    ASSERT_TRUE(store.write(100U, written.data(), written.size()));
    ASSERT_TRUE(store.read(100U, read.data(), read.size()));
    EXPECT_EQ(written, read);

    ASSERT_TRUE(store.erase(0U, 1024U));
    ASSERT_TRUE(store.read(100U, read.data(), read.size()));
    EXPECT_EQ((std::array<uint8_t, 5U>{0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU}), read);
}

} // namespace
