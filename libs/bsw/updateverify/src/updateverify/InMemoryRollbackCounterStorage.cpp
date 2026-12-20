/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <updateverify/InMemoryRollbackCounterStorage.h>

namespace updateverify
{

InMemoryRollbackCounterStorage::InMemoryRollbackCounterStorage(uint32_t initialCounter)
: _counter(initialCounter)
{}

bool InMemoryRollbackCounterStorage::read(uint32_t& counter)
{
    if (_readFails)
    {
        return false;
    }
    counter = _counter;
    return true;
}

bool InMemoryRollbackCounterStorage::write(uint32_t counter)
{
    if (_writeFails)
    {
        return false;
    }
    _counter = counter;
    ++_writeCount;
    return true;
}

} // namespace updateverify
