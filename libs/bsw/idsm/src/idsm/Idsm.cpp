/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <idsm/Idsm.h>

namespace idsm
{

namespace
{

bool isValidSeverity(Severity severity)
{
    return static_cast<uint8_t>(severity) <= static_cast<uint8_t>(Severity::Critical);
}

bool isValidSource(EventSource source)
{
    return static_cast<uint8_t>(source) <= static_cast<uint8_t>(EventSource::Other);
}

} // namespace

bool Idsm::defineEvent(uint32_t id, Severity severity, EventSource source, bool enabled)
{
    EventDefinition definition{};
    definition.id       = id;
    definition.severity = severity;
    definition.source   = source;
    definition.enabled  = enabled;
    return defineEvent(definition);
}

bool Idsm::defineEvent(EventDefinition const& definition)
{
    if (definition.id == INVALID_EVENT_ID || !isValidSeverity(definition.severity)
        || !isValidSource(definition.source))
    {
        return false;
    }
    if (definition.maxReportsPerWindow != 0U && definition.windowMs == 0U)
    {
        return false;
    }
    if (find(definition.id) != nullptr)
    {
        return false;
    }

    EventState* state = allocate();
    if (state == nullptr)
    {
        return false;
    }

    state->definition    = definition;
    state->counters      = EventCounters{};
    state->windowStartMs = 0U;
    state->windowCount   = 0U;
    state->used          = true;
    return true;
}

bool Idsm::isEventDefined(uint32_t id) const { return find(id) != nullptr; }

EventDefinition const* Idsm::getEventDefinition(uint32_t id) const
{
    EventState const* state = find(id);
    return (state != nullptr) ? &state->definition : nullptr;
}

size_t Idsm::getEventCount() const
{
    size_t count = 0U;
    for (auto const& state : events_)
    {
        if (state.used)
        {
            ++count;
        }
    }
    return count;
}

bool Idsm::setEventEnabled(uint32_t id, bool enabled)
{
    EventState* state = find(id);
    if (state == nullptr)
    {
        return false;
    }
    state->definition.enabled = enabled;
    return true;
}

bool Idsm::isEventEnabled(uint32_t id) const
{
    EventState const* state = find(id);
    return (state != nullptr) && state->definition.enabled;
}

void Idsm::setMinSeverity(Severity severity)
{
    if (isValidSeverity(severity))
    {
        minSeverity_ = severity;
    }
}

Severity Idsm::getMinSeverity() const { return minSeverity_; }

bool Idsm::setRateLimit(uint32_t id, uint32_t maxReportsPerWindow, uint32_t windowMs)
{
    if (maxReportsPerWindow != 0U && windowMs == 0U)
    {
        return false;
    }

    EventState* state = find(id);
    if (state == nullptr)
    {
        return false;
    }

    state->definition.maxReportsPerWindow = maxReportsPerWindow;
    state->definition.windowMs            = windowMs;
    state->windowStartMs                  = 0U;
    state->windowCount                    = 0U;
    return true;
}

bool Idsm::isEventAllowed(uint32_t id, uint32_t nowMs) const
{
    EventState const* state = find(id);
    if (state == nullptr || !state->definition.enabled)
    {
        return false;
    }
    if (state->definition.severity < minSeverity_)
    {
        return false;
    }
    return rateLimitAllows(*state, nowMs);
}

void Idsm::setSink(ReportSink sink) { sink_ = sink; }

bool Idsm::report(SecurityEvent const& event)
{
    EventState* state = find(event.id);
    if (state == nullptr)
    {
        return false;
    }

    EventCounters& counters = state->counters;
    ++counters.total;

    if (!state->definition.enabled || state->definition.severity < minSeverity_)
    {
        ++counters.filtered;
        return false;
    }

    if (state->definition.maxReportsPerWindow != 0U)
    {
        // Wrap-safe: unsigned subtraction is correct across the 32-bit rollover.
        uint32_t const elapsed = event.timestampMs - state->windowStartMs;
        if (elapsed >= state->definition.windowMs)
        {
            state->windowStartMs = event.timestampMs;
            state->windowCount   = 0U;
        }
        if (state->windowCount >= state->definition.maxReportsPerWindow)
        {
            ++counters.rateLimited;
            return false;
        }
    }

    if (pending_.full())
    {
        ++counters.dropped;
        ++droppedReports_;
        return false;
    }

    pending_.push(event);
    if (state->definition.maxReportsPerWindow != 0U)
    {
        ++state->windowCount;
    }
    ++counters.reported;
    return true;
}

void Idsm::mainFunction(uint32_t nowMs)
{
    for (auto& state : events_)
    {
        if (!state.used || state.definition.maxReportsPerWindow == 0U)
        {
            continue;
        }
        if ((nowMs - state.windowStartMs) >= state.definition.windowMs)
        {
            state.windowStartMs = nowMs;
            state.windowCount   = 0U;
        }
    }

    if (!sink_)
    {
        return;
    }

    // Bounded by the current backlog so reports generated by the sink itself
    // are deferred to the next call instead of extending this loop.
    size_t const pendingCount = pending_.size();
    for (size_t i = 0U; i < pendingCount; ++i)
    {
        if (pending_.empty())
        {
            break;
        }
        sink_(pending_.front());
        pending_.pop();
    }
}

EventCounters Idsm::getCounter(uint32_t id) const
{
    EventState const* state = find(id);
    return (state != nullptr) ? state->counters : EventCounters{};
}

bool Idsm::resetCounter(uint32_t id)
{
    EventState* state = find(id);
    if (state == nullptr)
    {
        return false;
    }
    state->counters = EventCounters{};
    return true;
}

void Idsm::resetCounters()
{
    for (auto& state : events_)
    {
        if (state.used)
        {
            state.counters = EventCounters{};
        }
    }
}

size_t Idsm::getPendingCount() const { return pending_.size(); }

uint32_t Idsm::getDroppedReportCount() const { return droppedReports_; }

Idsm::EventState* Idsm::find(uint32_t id)
{
    for (auto& state : events_)
    {
        if (state.used && state.definition.id == id)
        {
            return &state;
        }
    }
    return nullptr;
}

Idsm::EventState const* Idsm::find(uint32_t id) const
{
    for (auto const& state : events_)
    {
        if (state.used && state.definition.id == id)
        {
            return &state;
        }
    }
    return nullptr;
}

Idsm::EventState* Idsm::allocate()
{
    for (auto& state : events_)
    {
        if (!state.used)
        {
            return &state;
        }
    }
    return nullptr;
}

bool Idsm::rateLimitAllows(EventState const& state, uint32_t nowMs) const
{
    if (state.definition.maxReportsPerWindow == 0U)
    {
        return true;
    }
    // Wrap-safe: unsigned subtraction is correct across the 32-bit rollover.
    uint32_t const elapsed = nowMs - state.windowStartMs;
    if (elapsed >= state.definition.windowMs)
    {
        return true;
    }
    return state.windowCount < state.definition.maxReportsPerWindow;
}

} // namespace idsm
