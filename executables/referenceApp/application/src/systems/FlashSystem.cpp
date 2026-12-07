/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include "systems/FlashSystem.h"

namespace systems
{

FlashSystem::FlashSystem(
    ::async::ContextType const driverContext, ::flash::IFlashDriver& flashDriver)
{
    _flashWearStore.setFlashDriver(&flashDriver);
    setTransitionContext(driverContext);
}

void FlashSystem::init()
{
    (void)_flashWearStore.init();
    transitionDone();
}

void FlashSystem::run()
{
    _flashWearStore.mainFunction();
    transitionDone();
}

void FlashSystem::shutdown() { transitionDone(); }

} // namespace systems
