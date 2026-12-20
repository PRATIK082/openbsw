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
 * \ingroup safestate
 */

#include <safestate/SafeStateManager.h>

#include <string>
#include <utility>

namespace safestate
{

SafeStateManager& SafeStateManager::getInstance()
{
    static SafeStateManager instance;
    return instance;
}

SafeStateManager::SafeStateManager(modearbiter::ModeArbiter& modeArbiter)
: m_modeArbiter(&modeArbiter)
{}

void SafeStateManager::clear()
{
    m_actionHandlers.clear();
    m_reasonActions.clear();
    m_recoveryConditions.clear();
    m_defaultRecoveryCondition = RecoveryCondition();

    m_active = false;
    m_reason.clear();
    m_entryCount             = 0U;
    m_exitCount              = 0U;
    m_recoveryPending        = false;
    m_recoveryPendingSinceMs = 0U;
}

void SafeStateManager::registerSafeStateAction(std::string const& name, ActionHandler handler)
{
    m_actionHandlers[name] = std::move(handler);
}

bool SafeStateManager::unregisterSafeStateAction(std::string const& name)
{
    return m_actionHandlers.erase(name) > 0U;
}

bool SafeStateManager::hasSafeStateAction(std::string const& name) const
{
    return m_actionHandlers.find(name) != m_actionHandlers.end();
}

void SafeStateManager::setReasonActions(
    std::string const& reason, std::vector<std::string> const& actionNames)
{
    m_reasonActions[reason] = actionNames;
}

void SafeStateManager::addReasonAction(std::string const& reason, std::string const& actionName)
{
    m_reasonActions[reason].push_back(actionName);
}

std::vector<std::string> SafeStateManager::getReasonActions(std::string const& reason) const
{
    auto const it = m_reasonActions.find(reason);
    if (it == m_reasonActions.end())
    {
        return {};
    }
    return it->second;
}

void SafeStateManager::setRecoveryCondition(std::string const& reason, RecoveryCondition condition)
{
    m_recoveryConditions[reason] = std::move(condition);
}

void SafeStateManager::setDefaultRecoveryCondition(RecoveryCondition condition)
{
    m_defaultRecoveryCondition = std::move(condition);
}

void SafeStateManager::setRecoveryConfirmationTime(uint32_t const ms)
{
    m_recoveryConfirmationTimeMs = ms;
}

bool SafeStateManager::enterSafeState(std::string const& reason)
{
    if (reason.empty() || m_active)
    {
        return false;
    }

    m_active                 = true;
    m_reason                 = reason;
    m_recoveryPending        = false;
    m_recoveryPendingSinceMs = 0U;
    ++m_entryCount;

    m_modeArbiter->requestMode(SAFE_ECU_MODE);
    runActions(reason);
    return true;
}

bool SafeStateManager::exitSafeState()
{
    if (!m_active)
    {
        return false;
    }
    if (!isRecoveryAllowed())
    {
        // Stay latched: something must not leave the safe state without a
        // satisfied recovery condition.
        requestSafeModeIfNeeded();
        return false;
    }

    m_active = false;
    m_reason.clear();
    m_recoveryPending        = false;
    m_recoveryPendingSinceMs = 0U;
    ++m_exitCount;

    m_modeArbiter->requestMode(NORMAL_ECU_MODE);
    return true;
}

bool SafeStateManager::isSafeStateActive() const { return m_active; }

std::string const& SafeStateManager::getSafeStateReason() const { return m_reason; }

bool SafeStateManager::isRecoveryAllowed() const
{
    if (!m_active)
    {
        return false;
    }
    auto const it = m_recoveryConditions.find(m_reason);
    if ((it != m_recoveryConditions.end()) && it->second)
    {
        return it->second();
    }
    if (m_defaultRecoveryCondition)
    {
        return m_defaultRecoveryCondition();
    }
    // No condition registered: the safe state stays latched.
    return false;
}

uint32_t SafeStateManager::getEntryCount() const { return m_entryCount; }

uint32_t SafeStateManager::getExitCount() const { return m_exitCount; }

void SafeStateManager::mainFunction(uint32_t const nowMs)
{
    if (!m_active)
    {
        return;
    }

    if (!isRecoveryAllowed())
    {
        m_recoveryPending = false;
        requestSafeModeIfNeeded();
        return;
    }

    if (m_recoveryConfirmationTimeMs == 0U)
    {
        exitSafeState();
        return;
    }

    if (!m_recoveryPending)
    {
        m_recoveryPending        = true;
        m_recoveryPendingSinceMs = nowMs;
        return;
    }

    if ((nowMs - m_recoveryPendingSinceMs) < m_recoveryConfirmationTimeMs)
    {
        return;
    }
    exitSafeState();
}

void SafeStateManager::registerModeArbiterActions()
{
    m_modeArbiter->registerActionHandler(
        MODE_ACTION_ENTER, [this](modearbiter::EcuMode) { enterSafeState(MODE_ACTION_ENTER); });
    m_modeArbiter->registerActionHandler(
        MODE_ACTION_EXIT, [this](modearbiter::EcuMode) { exitSafeState(); });
}

modearbiter::ModeArbiter& SafeStateManager::getModeArbiter() const { return *m_modeArbiter; }

void SafeStateManager::runActions(std::string const& reason)
{
    auto const actionsIt = m_reasonActions.find(reason);
    if (actionsIt == m_reasonActions.end())
    {
        return;
    }
    for (auto const& name : actionsIt->second)
    {
        auto const handlerIt = m_actionHandlers.find(name);
        if ((handlerIt != m_actionHandlers.end()) && handlerIt->second)
        {
            handlerIt->second();
        }
    }
}

void SafeStateManager::requestSafeModeIfNeeded()
{
    if (m_modeArbiter->getCurrentMode() != SAFE_ECU_MODE)
    {
        m_modeArbiter->requestMode(SAFE_ECU_MODE);
    }
}

} // namespace safestate
