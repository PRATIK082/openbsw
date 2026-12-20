/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <faultinjection/FaultInjector.h>

#include <cstring>

namespace faultinjection
{

FaultInjector& FaultInjector::instance()
{
    static FaultInjector injector;
    return injector;
}

FaultId FaultInjector::defineFault(char const* name)
{
    if ((name == nullptr) || (name[0] == '\0'))
    {
        return INVALID_FAULT_ID;
    }

    for (std::size_t i = 0U; i < _definedCount; ++i)
    {
        if (std::strncmp(_slots[i].name.data(), name, MAX_FAULT_NAME_LEN) == 0)
        {
            return static_cast<FaultId>(i);
        }
    }

    if (_definedCount >= MAX_FAULTS)
    {
        return INVALID_FAULT_ID;
    }

    Slot& entry   = _slots[_definedCount];
    entry.defined = true;
    std::size_t i = 0U;
    while ((i < MAX_FAULT_NAME_LEN) && (name[i] != '\0'))
    {
        entry.name[i] = name[i];
        ++i;
    }
    entry.name[i] = '\0';

    FaultId const id = static_cast<FaultId>(_definedCount);
    ++_definedCount;
    return id;
}

bool FaultInjector::inject(FaultId id, std::uint16_t count)
{
    Slot* const target = slot(id);
    if (target == nullptr)
    {
        return false;
    }

    if (!target->permanent)
    {
        target->remaining = count;
    }
    return true;
}

bool FaultInjector::injectPermanent(FaultId id)
{
    Slot* const target = slot(id);
    if (target == nullptr)
    {
        return false;
    }

    target->permanent = true;
    return true;
}

bool FaultInjector::clear(FaultId id)
{
    Slot* const target = slot(id);
    if (target == nullptr)
    {
        return false;
    }

    target->remaining = 0U;
    target->permanent = false;
    return true;
}

bool FaultInjector::isInjected(FaultId id) const
{
    Slot const* const target = slot(id);
    if (target == nullptr)
    {
        return false;
    }

    return target->permanent || (target->remaining > 0U);
}

bool FaultInjector::consume(FaultId id)
{
    Slot* const target = slot(id);
    if (target == nullptr)
    {
        return false;
    }

    if (target->permanent)
    {
        return true;
    }

    if (target->remaining == 0U)
    {
        return false;
    }

    --target->remaining;
    return true;
}

std::uint16_t FaultInjector::getRemainingCount(FaultId id) const
{
    Slot const* const target = slot(id);
    if (target == nullptr)
    {
        return 0U;
    }

    if (target->permanent)
    {
        return PERMANENT_REMAINING;
    }

    return target->remaining;
}

void FaultInjector::reset()
{
    _slots        = {};
    _definedCount = 0U;
}

bool FaultInjector::isValid(FaultId id) const { return id < _definedCount; }

FaultInjector::Slot* FaultInjector::slot(FaultId id)
{
    if (!isValid(id))
    {
        return nullptr;
    }
    return &_slots[id];
}

FaultInjector::Slot const* FaultInjector::slot(FaultId id) const
{
    if (!isValid(id))
    {
        return nullptr;
    }
    return &_slots[id];
}

} // namespace faultinjection
