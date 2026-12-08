/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <pfm/ProgramFlowMonitor.h>

namespace pfm
{

ProgramFlowMonitor& ProgramFlowMonitor::instance()
{
    static ProgramFlowMonitor inst{};
    return inst;
}

void ProgramFlowMonitor::clear()
{
    for (size_t i = 0U; i < _checkpointCount; ++i)
    {
        _checkpoints[i] = CheckpointConfig{};
    }
    for (size_t i = 0U; i < _contextCount; ++i)
    {
        _contexts[i] = ContextState{};
    }
    _checkpointCount = 0U;
    _contextCount    = 0U;
    _nowMs           = 0U;
}

bool ProgramFlowMonitor::addCheckpoint(CheckpointConfig const& config)
{
    if (config.id == INVALID_CHECKPOINT)
    {
        return false;
    }
    if (_checkpointCount >= MAX_CHECKPOINTS)
    {
        return false;
    }
    if (indexOfCheckpoint(config.id) < _checkpointCount)
    {
        return false;
    }
    _checkpoints[_checkpointCount] = config;
    ++_checkpointCount;
    return true;
}

bool ProgramFlowMonitor::addCheckpoint(
    CheckpointId id, uint32_t allowedPredecessorMask, uint32_t maxIntervalMs)
{
    CheckpointConfig config{};
    config.id                     = id;
    config.allowedPredecessorMask = allowedPredecessorMask;
    config.maxIntervalMs          = maxIntervalMs;
    return addCheckpoint(config);
}

bool ProgramFlowMonitor::addTransition(CheckpointId from, CheckpointId to)
{
    size_t const fromIndex = indexOfCheckpoint(from);
    size_t const toIndex   = indexOfCheckpoint(to);
    if ((fromIndex >= _checkpointCount) || (toIndex >= _checkpointCount))
    {
        return false;
    }
    _checkpoints[toIndex].allowedPredecessorMask |=
        uint32_t{1U} << static_cast<uint32_t>(fromIndex);
    return true;
}

bool ProgramFlowMonitor::addContext(ContextConfig const& config)
{
    if (config.id == INVALID_CONTEXT)
    {
        return false;
    }
    if (_contextCount >= MAX_CONTEXTS)
    {
        return false;
    }
    if (indexOfContext(config.id) < _contextCount)
    {
        return false;
    }
    ContextState state{};
    state.config             = config;
    _contexts[_contextCount] = state;
    ++_contextCount;
    return true;
}

bool ProgramFlowMonitor::addContext(ContextId id, CheckpointId initialCheckpoint, bool resetOnError)
{
    ContextConfig config{};
    config.id                = id;
    config.initialCheckpoint = initialCheckpoint;
    config.resetOnError      = resetOnError;
    return addContext(config);
}

bool ProgramFlowMonitor::validateConfiguration() const
{
    uint32_t validSlots = 0xFFFFFFFFU;
    if (_checkpointCount < MAX_CHECKPOINTS)
    {
        validSlots = (uint32_t{1U} << static_cast<uint32_t>(_checkpointCount)) - 1U;
    }
    for (size_t i = 0U; i < _checkpointCount; ++i)
    {
        if ((_checkpoints[i].allowedPredecessorMask & ~validSlots) != 0U)
        {
            return false;
        }
    }
    for (size_t i = 0U; i < _contextCount; ++i)
    {
        CheckpointId const initial = _contexts[i].config.initialCheckpoint;
        if ((initial != INVALID_CHECKPOINT) && (indexOfCheckpoint(initial) >= _checkpointCount))
        {
            return false;
        }
    }
    return true;
}

bool ProgramFlowMonitor::hasCheckpoint(CheckpointId id) const
{
    return indexOfCheckpoint(id) < _checkpointCount;
}

bool ProgramFlowMonitor::hasContext(ContextId id) const
{
    return indexOfContext(id) < _contextCount;
}

bool ProgramFlowMonitor::reportCheckpoint(ContextId context, CheckpointId id)
{
    return reportCheckpoint(context, id, _nowMs);
}

bool ProgramFlowMonitor::reportCheckpoint(ContextId context, CheckpointId id, uint32_t nowMs)
{
    ContextState* state = findContext(context);
    if (state == nullptr)
    {
        return false;
    }

    size_t const checkpointIndex = indexOfCheckpoint(id);
    if (checkpointIndex >= _checkpointCount)
    {
        reportError(*state, ErrorType::UnknownCheckpoint, state->currentCheckpoint, id, nowMs);
        return false;
    }

    CheckpointConfig const& checkpoint = _checkpoints[checkpointIndex];
    bool accepted                      = false;
    if (state->currentCheckpoint == INVALID_CHECKPOINT)
    {
        // Entry into the flow: a root checkpoint or the configured entry checkpoint.
        accepted = (checkpoint.allowedPredecessorMask == 0U)
                   || (checkpoint.id == state->config.initialCheckpoint);
    }
    else
    {
        size_t const currentIndex = indexOfCheckpoint(state->currentCheckpoint);
        uint32_t const currentBit = (currentIndex < _checkpointCount)
                                        ? (uint32_t{1U} << static_cast<uint32_t>(currentIndex))
                                        : 0U;
        accepted = (checkpoint.allowedPredecessorMask & currentBit) != 0U;
    }

    if (!accepted)
    {
        reportError(*state, ErrorType::UnexpectedCheckpoint, state->currentCheckpoint, id, nowMs);
        return false;
    }

    state->currentCheckpoint = id;
    state->lastCheckpointMs  = nowMs;
    if (checkpoint.maxIntervalMs > 0U)
    {
        state->deadlineMs     = nowMs + checkpoint.maxIntervalMs;
        state->deadlineActive = true;
    }
    else
    {
        state->deadlineActive = false;
    }
    return true;
}

void ProgramFlowMonitor::mainFunction(uint32_t nowMs)
{
    _nowMs = nowMs;
    for (size_t i = 0U; i < _contextCount; ++i)
    {
        ContextState& state = _contexts[i];
        if (!state.deadlineActive || !isTimeReached(nowMs, state.deadlineMs))
        {
            continue;
        }
        // Report once per armed deadline; a new checkpoint re-arms supervision.
        state.deadlineActive = false;
        reportError(state,
                    ErrorType::DeadlineMissed,
                    state.currentCheckpoint,
                    INVALID_CHECKPOINT,
                    nowMs);
    }
}

bool ProgramFlowMonitor::reset(ContextId context)
{
    ContextState* state = findContext(context);
    if (state == nullptr)
    {
        return false;
    }
    resetFlowState(*state);
    state->violationCount      = 0U;
    state->missedDeadlineCount = 0U;
    return true;
}

void ProgramFlowMonitor::resetAll()
{
    for (size_t i = 0U; i < _contextCount; ++i)
    {
        ContextState& state = _contexts[i];
        resetFlowState(state);
        state.violationCount      = 0U;
        state.missedDeadlineCount = 0U;
    }
}

uint32_t ProgramFlowMonitor::getViolationCount(ContextId context) const
{
    ContextState const* state = findContext(context);
    return (state == nullptr) ? 0U : state->violationCount;
}

uint32_t ProgramFlowMonitor::getMissedDeadlineCount(ContextId context) const
{
    ContextState const* state = findContext(context);
    return (state == nullptr) ? 0U : state->missedDeadlineCount;
}

CheckpointId ProgramFlowMonitor::getCurrentCheckpoint(ContextId context) const
{
    ContextState const* state = findContext(context);
    return (state == nullptr) ? INVALID_CHECKPOINT : state->currentCheckpoint;
}

bool ProgramFlowMonitor::isDeadlineActive(ContextId context) const
{
    ContextState const* state = findContext(context);
    return (state != nullptr) && state->deadlineActive;
}

size_t ProgramFlowMonitor::indexOfCheckpoint(CheckpointId id) const
{
    for (size_t i = 0U; i < _checkpointCount; ++i)
    {
        if (_checkpoints[i].id == id)
        {
            return i;
        }
    }
    return _checkpointCount;
}

size_t ProgramFlowMonitor::indexOfContext(ContextId id) const
{
    for (size_t i = 0U; i < _contextCount; ++i)
    {
        if (_contexts[i].config.id == id)
        {
            return i;
        }
    }
    return _contextCount;
}

ProgramFlowMonitor::ContextState* ProgramFlowMonitor::findContext(ContextId id)
{
    size_t const index = indexOfContext(id);
    return (index < _contextCount) ? &_contexts[index] : nullptr;
}

ProgramFlowMonitor::ContextState const* ProgramFlowMonitor::findContext(ContextId id) const
{
    size_t const index = indexOfContext(id);
    return (index < _contextCount) ? &_contexts[index] : nullptr;
}

void ProgramFlowMonitor::reportError(ContextState& context,
                                     ErrorType type,
                                     CheckpointId expected,
                                     CheckpointId actual,
                                     uint32_t nowMs)
{
    if (type == ErrorType::DeadlineMissed)
    {
        ++context.missedDeadlineCount;
    }
    else
    {
        ++context.violationCount;
    }

    ErrorInfo const info{context.config.id, type, expected, actual, nowMs};
    if (_errorCallback)
    {
        _errorCallback(info);
    }
    if (_recoveryAction)
    {
        _recoveryAction();
    }
    if (context.config.resetOnError)
    {
        resetFlowState(context);
    }
}

void ProgramFlowMonitor::resetFlowState(ContextState& context)
{
    context.currentCheckpoint = INVALID_CHECKPOINT;
    context.lastCheckpointMs  = 0U;
    context.deadlineMs        = 0U;
    context.deadlineActive    = false;
}

bool ProgramFlowMonitor::isTimeReached(uint32_t nowMs, uint32_t deadlineMs)
{
    // Wrap-safe comparison: the difference is small when nowMs is at or past the
    // deadline. Assumes supervision intervals are below 2^31 ms (~24.8 days).
    return (nowMs - deadlineMs) < 0x80000000U;
}

} // namespace pfm
