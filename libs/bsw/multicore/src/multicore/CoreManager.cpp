/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <multicore/CoreManager.h>

#include <cstring>

namespace multicore
{

CoreManager::CoreManager(ICoreLauncher* launcher, std::uint32_t heartbeatTimeoutMs)
: launcher_(launcher), heartbeatTimeoutMs_(heartbeatTimeoutMs)
{}

bool CoreManager::registerCore(CoreId id, char const* name)
{
    if ((id == INVALID_CORE_ID) || (name == nullptr))
    {
        return false;
    }
    if (findCore(id) != nullptr)
    {
        return false;
    }

    std::size_t const nameLength = std::strlen(name);
    if (nameLength > MAX_CORE_NAME_LENGTH)
    {
        return false;
    }

    CoreSlot* slot = nullptr;
    for (CoreSlot& candidate : cores_)
    {
        if (!candidate.registered)
        {
            slot = &candidate;
            break;
        }
    }
    if (slot == nullptr)
    {
        return false;
    }

    slot->registered = true;
    slot->id         = id;
    slot->state      = CoreState::Offline;
    std::memcpy(slot->name, name, nameLength + 1U);
    return true;
}

bool CoreManager::isRegistered(CoreId id) const { return findCore(id) != nullptr; }

std::uint8_t CoreManager::getRegisteredCoreCount() const
{
    std::uint8_t count = 0U;
    for (CoreSlot const& slot : cores_)
    {
        if (slot.registered)
        {
            ++count;
        }
    }
    return count;
}

bool CoreManager::startCore(CoreId id)
{
    CoreSlot* slot = findCore(id);
    if (slot == nullptr)
    {
        return false;
    }
    if ((slot->state != CoreState::Offline) && (slot->state != CoreState::Halted)
        && (slot->state != CoreState::Failed))
    {
        return false;
    }

    slot->startPending  = true;
    slot->stopPending   = false;
    slot->heartbeatSeen = false;
    ++slot->startRequestCount;
    transitionTo(*slot, CoreState::Booting);
    return true;
}

bool CoreManager::notifyBooted(CoreId id)
{
    CoreSlot* slot = findCore(id);
    if ((slot == nullptr) || (slot->state != CoreState::Booting))
    {
        return false;
    }

    slot->startPending  = false;
    slot->heartbeatSeen = false;
    transitionTo(*slot, CoreState::Running);
    return true;
}

bool CoreManager::requestStop(CoreId id)
{
    CoreSlot* slot = findCore(id);
    if (slot == nullptr)
    {
        return false;
    }
    if ((slot->state == CoreState::Offline) || (slot->state == CoreState::Halted))
    {
        return false;
    }

    slot->stopPending = true;
    ++slot->stopRequestCount;
    return true;
}

bool CoreManager::setState(CoreId id, CoreState state)
{
    CoreSlot* slot = findCore(id);
    if (slot == nullptr)
    {
        return false;
    }

    transitionTo(*slot, state);
    if ((state == CoreState::Offline) || (state == CoreState::Halted)
        || (state == CoreState::Failed))
    {
        slot->startPending  = false;
        slot->stopPending   = false;
        slot->heartbeatSeen = false;
    }
    return true;
}

CoreState CoreManager::getState(CoreId id) const
{
    CoreSlot const* slot = findCore(id);
    return (slot == nullptr) ? CoreState::Offline : slot->state;
}

bool CoreManager::isRunning(CoreId id) const { return getState(id) == CoreState::Running; }

char const* CoreManager::getName(CoreId id) const
{
    CoreSlot const* slot = findCore(id);
    return (slot == nullptr) ? "" : slot->name;
}

bool CoreManager::notifyAlive(CoreId id) { return notifyAlive(id, nowMs_); }

bool CoreManager::notifyAlive(CoreId id, std::uint32_t nowMs)
{
    CoreSlot* slot = findCore(id);
    if (slot == nullptr)
    {
        return false;
    }

    ++slot->heartbeatCount;
    slot->lastHeartbeatMs = nowMs;
    slot->heartbeatSeen   = true;
    return true;
}

void CoreManager::mainFunction(std::uint32_t nowMs)
{
    nowMs_ = nowMs;

    for (CoreSlot& slot : cores_)
    {
        if (!slot.registered)
        {
            continue;
        }

        if (slot.startPending)
        {
            slot.startPending = false;
            if ((launcher_ != nullptr) && !launcher_->start(slot.id))
            {
                transitionTo(slot, CoreState::Failed);
            }
        }

        if (slot.stopPending)
        {
            slot.stopPending = false;
            if (launcher_ != nullptr)
            {
                launcher_->requestStop(slot.id);
            }
            slot.heartbeatSeen = false;
            transitionTo(slot, CoreState::Halted);
        }

        if ((slot.state == CoreState::Running) && slot.heartbeatSeen
            && ((nowMs - slot.lastHeartbeatMs) > heartbeatTimeoutMs_))
        {
            slot.heartbeatSeen = false;
            transitionTo(slot, CoreState::Failed);
        }
    }
}

void CoreManager::setHeartbeatTimeoutMs(std::uint32_t timeoutMs)
{
    heartbeatTimeoutMs_ = timeoutMs;
}

std::uint32_t CoreManager::getHeartbeatTimeoutMs() const { return heartbeatTimeoutMs_; }

std::uint8_t CoreManager::countByState(CoreState state) const
{
    std::uint8_t count = 0U;
    for (CoreSlot const& slot : cores_)
    {
        if (slot.registered && (slot.state == state))
        {
            ++count;
        }
    }
    return count;
}

std::uint8_t CoreManager::getActiveCoreCount() const
{
    std::uint8_t count = 0U;
    for (CoreSlot const& slot : cores_)
    {
        if (slot.registered
            && ((slot.state == CoreState::Booting) || (slot.state == CoreState::Running)))
        {
            ++count;
        }
    }
    return count;
}

EcuState CoreManager::getEcuState() const
{
    std::uint8_t const registeredCores = getRegisteredCoreCount();
    if (registeredCores == 0U)
    {
        return EcuState::Offline;
    }
    if (countByState(CoreState::Failed) > 0U)
    {
        return EcuState::Failed;
    }
    if (countByState(CoreState::Running) == registeredCores)
    {
        return EcuState::Running;
    }
    if (countByState(CoreState::Halted) == registeredCores)
    {
        return EcuState::Shutdown;
    }
    if (countByState(CoreState::Offline) == registeredCores)
    {
        return EcuState::Offline;
    }
    if (countByState(CoreState::Booting) > 0U)
    {
        return EcuState::Startup;
    }
    return EcuState::Mixed;
}

std::uint32_t CoreManager::getHeartbeatCount(CoreId id) const
{
    CoreSlot const* slot = findCore(id);
    return (slot == nullptr) ? 0U : slot->heartbeatCount;
}

std::uint32_t CoreManager::getStartRequestCount(CoreId id) const
{
    CoreSlot const* slot = findCore(id);
    return (slot == nullptr) ? 0U : slot->startRequestCount;
}

std::uint32_t CoreManager::getStopRequestCount(CoreId id) const
{
    CoreSlot const* slot = findCore(id);
    return (slot == nullptr) ? 0U : slot->stopRequestCount;
}

std::uint32_t CoreManager::getFailureCount(CoreId id) const
{
    CoreSlot const* slot = findCore(id);
    return (slot == nullptr) ? 0U : slot->failureCount;
}

CoreManager::CoreSlot* CoreManager::findCore(CoreId id)
{
    for (CoreSlot& slot : cores_)
    {
        if (slot.registered && (slot.id == id))
        {
            return &slot;
        }
    }
    return nullptr;
}

CoreManager::CoreSlot const* CoreManager::findCore(CoreId id) const
{
    for (CoreSlot const& slot : cores_)
    {
        if (slot.registered && (slot.id == id))
        {
            return &slot;
        }
    }
    return nullptr;
}

void CoreManager::transitionTo(CoreSlot& slot, CoreState state)
{
    if (slot.state == state)
    {
        return;
    }
    if ((state == CoreState::Failed) && (slot.state != CoreState::Failed))
    {
        ++slot.failureCount;
    }
    slot.state = state;
}

} // namespace multicore
