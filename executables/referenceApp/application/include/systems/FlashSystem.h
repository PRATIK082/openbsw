/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#pragma once

#include <async/Async.h>
#include <bsp/flash/IFlashDriver.h>
#include <lifecycle/AsyncLifecycleComponent.h>
#include <persistence/FlashWearStore.h>

namespace systems
{

/// Lifecycle component that binds the wear-levelled flash store to a platform
/// flash driver. Enabled only on platforms that provide an IFlashDriver.
class FlashSystem : public ::lifecycle::AsyncLifecycleComponent
{
public:
    FlashSystem(::async::ContextType driverContext, ::flash::IFlashDriver& flashDriver);
    FlashSystem(FlashSystem const&)            = delete;
    FlashSystem& operator=(FlashSystem const&) = delete;

    void init() final;
    void run() final;
    void shutdown() final;

    ::persistence::FlashWearStore& getFlashWearStore() { return _flashWearStore; }

private:
    ::persistence::FlashWearStore _flashWearStore;
};

} // namespace systems
