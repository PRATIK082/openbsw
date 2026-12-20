/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <obd2/InMemoryOdbDataProvider.h>

namespace obd2
{

bool InMemoryOdbDataProvider::getFreezeFrameDtc(uint8_t frameNumber, uint16_t& dtc) const
{
    auto const it = _freezeFrames.find(frameNumber);
    if (it == _freezeFrames.end())
    {
        return false;
    }
    dtc = it->second;
    return true;
}

} // namespace obd2
