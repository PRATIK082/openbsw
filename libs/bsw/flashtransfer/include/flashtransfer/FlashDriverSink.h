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
 * \file
 * \ingroup flashtransfer
 */

#pragma once

#include <bsp/flash/IFlashDriver.h>
#include <flashtransfer/FlashTransferSession.h>

namespace flashtransfer
{

/// Adapter that binds a FlashTransferSession to the BSP flash driver.
class FlashDriverSink : public IFlashSink
{
public:
    explicit FlashDriverSink(::flash::IFlashDriver& driver) : _driver(driver) {}

    bool erase(uint32_t address, uint32_t size) override
    {
        return _driver.erase(address, size) == ::flash::IFlashDriver::FLASH_OP_SUCCESSFUL;
    }

    bool write(uint32_t address, uint8_t const* data, uint32_t size) override
    {
        return _driver.write(address, data, size) == ::flash::IFlashDriver::FLASH_OP_SUCCESSFUL;
    }

    bool flush() override
    {
        return _driver.flush() == ::flash::IFlashDriver::FLASH_OP_SUCCESSFUL;
    }

private:
    ::flash::IFlashDriver& _driver;
};

} // namespace flashtransfer
