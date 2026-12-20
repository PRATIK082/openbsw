/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <timingprotection/ExecutionTimeMonitor.h>

namespace timingprotection
{

namespace
{

void copyName(char (&destination)[MAX_ENTITY_NAME_LENGTH + 1U], char const* source)
{
    size_t length = 0U;
    if (source != nullptr)
    {
        while ((length < MAX_ENTITY_NAME_LENGTH) && (source[length] != '\0'))
        {
            destination[length] = source[length];
            ++length;
        }
    }
    destination[length] = '\0';
}

} // namespace

bool ExecutionTimeMonitor::registerEntity(uint16_t id,
                                          char const* name,
                                          uint32_t minTimeMs,
                                          uint32_t maxTimeMs)
{
    if (find(id) != nullptr)
    {
        return false;
    }
    if ((maxTimeMs != 0U) && (minTimeMs > maxTimeMs))
    {
        return false;
    }

    for (auto& entity : _entities)
    {
        if (!entity.used)
        {
            entity           = Entity{};
            entity.used      = true;
            entity.id        = id;
            entity.minTimeMs = minTimeMs;
            entity.maxTimeMs = maxTimeMs;
            copyName(entity.name, name);
            ++_entityCount;
            return true;
        }
    }
    return false;
}

bool ExecutionTimeMonitor::unregisterEntity(uint16_t id)
{
    Entity* entity = find(id);
    if (entity == nullptr)
    {
        return false;
    }
    *entity = Entity{};
    --_entityCount;
    return true;
}

bool ExecutionTimeMonitor::start(uint16_t id, uint32_t nowMs)
{
    Entity* entity = find(id);
    if ((entity == nullptr) || entity->running)
    {
        return false;
    }
    entity->running       = true;
    entity->timedOut      = false;
    entity->violated      = false;
    entity->startMs       = nowMs;
    entity->lastElapsedMs = 0U;
    return true;
}

bool ExecutionTimeMonitor::stop(uint16_t id, uint32_t nowMs)
{
    Entity* entity = find(id);
    if ((entity == nullptr) || !entity->running)
    {
        return false;
    }

    uint32_t const elapsed = nowMs - entity->startMs;
    entity->lastElapsedMs  = elapsed;
    entity->running        = false;

    if ((entity->minTimeMs != 0U) && (elapsed < entity->minTimeMs))
    {
        recordViolation(*entity, ViolationType::TooFast);
    }
    if ((entity->maxTimeMs != 0U) && (elapsed > entity->maxTimeMs) && !entity->timedOut)
    {
        recordViolation(*entity, ViolationType::DeadlineExceeded);
    }
    entity->timedOut = false;
    return true;
}

void ExecutionTimeMonitor::mainFunction(uint32_t nowMs)
{
    for (auto& entity : _entities)
    {
        if (!entity.used || !entity.running)
        {
            continue;
        }

        uint32_t const elapsed = nowMs - entity.startMs;
        entity.lastElapsedMs   = elapsed;

        if ((entity.maxTimeMs != 0U) && !entity.timedOut && (elapsed > entity.maxTimeMs))
        {
            entity.timedOut = true;
            recordViolation(entity, ViolationType::DeadlineExceeded);
        }
    }
}

bool ExecutionTimeMonitor::isRegistered(uint16_t id) const
{
    return find(id) != nullptr;
}

bool ExecutionTimeMonitor::isRunning(uint16_t id) const
{
    Entity const* entity = find(id);
    return (entity != nullptr) && entity->running;
}

bool ExecutionTimeMonitor::isViolated(uint16_t id) const
{
    Entity const* entity = find(id);
    return (entity != nullptr) && entity->violated;
}

uint32_t ExecutionTimeMonitor::getViolationCount(uint16_t id) const
{
    Entity const* entity = find(id);
    return (entity != nullptr) ? entity->violationCount : 0U;
}

uint32_t ExecutionTimeMonitor::getLastElapsedMs(uint16_t id) const
{
    Entity const* entity = find(id);
    return (entity != nullptr) ? entity->lastElapsedMs : 0U;
}

uint16_t ExecutionTimeMonitor::getEntityCount() const
{
    return _entityCount;
}

char const* ExecutionTimeMonitor::getName(uint16_t id) const
{
    Entity const* entity = find(id);
    return (entity != nullptr) ? entity->name : "";
}

ExecutionTimeMonitor::Entity* ExecutionTimeMonitor::find(uint16_t id)
{
    for (auto& entity : _entities)
    {
        if (entity.used && (entity.id == id))
        {
            return &entity;
        }
    }
    return nullptr;
}

ExecutionTimeMonitor::Entity const* ExecutionTimeMonitor::find(uint16_t id) const
{
    for (auto const& entity : _entities)
    {
        if (entity.used && (entity.id == id))
        {
            return &entity;
        }
    }
    return nullptr;
}

void ExecutionTimeMonitor::recordViolation(Entity& entity, ViolationType type)
{
    entity.violated = true;
    ++entity.violationCount;
    if (_violationCallback.is_valid())
    {
        _violationCallback(entity.id, type);
    }
}

} // namespace timingprotection
