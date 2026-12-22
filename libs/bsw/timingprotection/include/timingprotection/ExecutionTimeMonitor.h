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
 * \ingroup timingprotection
 * \req SYS-MW-008 Execution time supervision and violations.
 * \trace TEST: ExecutionTimeMonitorTest (libs/bsw/timingprotection/test)
 */

#pragma once

#include <cstddef>
#include <cstdint>

#include <etl/array.h>
#include <etl/delegate.h>

namespace timingprotection
{

/// Maximum number of entities supervised by one ExecutionTimeMonitor.
static constexpr uint16_t MAX_ENTITIES = 16U;
/// Maximum length of an entity name, excluding the terminating null character.
static constexpr size_t MAX_ENTITY_NAME_LENGTH = 32U;

/// Kind of execution time violation.
enum class ViolationType : uint8_t
{
    /// Execution finished before the configured minimum time.
    TooFast,
    /// Execution exceeded the configured maximum time.
    DeadlineExceeded
};

/// Callback invoked once for every recorded violation.
using ViolationCallback = etl::delegate<void(uint16_t id, ViolationType type)>;

/**
 * Execution time supervision for a bounded set of entities.
 *
 * Every entity is registered with a minimum and/or maximum execution time.
 * Measurements are started and stopped with explicit timestamps, so the class
 * has no clock dependency; the caller passes a monotonic millisecond counter.
 *
 * Semantics:
 * - minTimeMs == 0 disables the "too fast" check.
 * - maxTimeMs == 0 disables the deadline check (only the minimum is checked).
 * - The window is inclusive: minTimeMs <= elapsed <= maxTimeMs is accepted.
 * - Elapsed time uses unsigned wrap-around arithmetic, so one wrap of the
 *   millisecond counter is handled correctly.
 * - mainFunction() supervises entities that are still running. A deadline
 *   violation is reported once per measurement and the entity is marked as
 *   timed out, but it keeps running until stop() is called. stop() does not
 *   report the same overrun a second time.
 *
 * The implementation uses fixed-size storage only (no dynamic allocation)
 * and is not internally synchronized.
 */
class ExecutionTimeMonitor
{
public:
    ExecutionTimeMonitor() = default;

    ExecutionTimeMonitor(ExecutionTimeMonitor const&)            = delete;
    ExecutionTimeMonitor& operator=(ExecutionTimeMonitor const&) = delete;

    // ---- configuration ------------------------------------------------------

    /// Register a supervised entity.
    /// Returns false if \p id is already registered, the table is full, or
    /// maxTimeMs is non-zero and smaller than minTimeMs.
    bool registerEntity(uint16_t id, char const* name, uint32_t minTimeMs, uint32_t maxTimeMs);
    /// Remove an entity and clear its state and counters.
    /// Returns false for unknown ids.
    bool unregisterEntity(uint16_t id);

    // ---- runtime ------------------------------------------------------------

    /// Start a measurement. Returns false for unknown ids or if the entity is
    /// already running.
    bool start(uint16_t id, uint32_t nowMs);
    /// Stop a measurement, check the window and record a violation if the
    /// elapsed time is outside of it. Returns false for unknown ids or if the
    /// entity is not running. Returns true when the measurement completed,
    /// even if a violation was recorded.
    bool stop(uint16_t id, uint32_t nowMs);
    /// Supervise running entities against their maximum time. Call cyclically
    /// with a monotonic millisecond time.
    void mainFunction(uint32_t nowMs);

    // ---- diagnostics --------------------------------------------------------

    bool isRegistered(uint16_t id) const;
    bool isRunning(uint16_t id) const;
    /// True if the current or last completed measurement recorded a violation.
    bool isViolated(uint16_t id) const;
    /// Total number of violations since registration (or last reset).
    uint32_t getViolationCount(uint16_t id) const;
    /// Elapsed time of the last completed measurement, or the elapsed time
    /// seen by the most recent mainFunction() call while running.
    uint32_t getLastElapsedMs(uint16_t id) const;
    /// Number of currently registered entities.
    uint16_t getEntityCount() const;
    /// Registered name, or an empty string for unknown ids.
    char const* getName(uint16_t id) const;

    // ---- hooks --------------------------------------------------------------

    /// Optional notification invoked synchronously for every recorded violation.
    void setViolationCallback(ViolationCallback callback) { _violationCallback = callback; }

private:
    struct Entity
    {
        bool used{false};
        bool running{false};
        bool timedOut{false};
        bool violated{false};
        uint16_t id{0U};
        uint32_t minTimeMs{0U};
        uint32_t maxTimeMs{0U};
        uint32_t startMs{0U};
        uint32_t lastElapsedMs{0U};
        uint32_t violationCount{0U};
        char name[MAX_ENTITY_NAME_LENGTH + 1U]{};
    };

    Entity* find(uint16_t id);
    Entity const* find(uint16_t id) const;
    void recordViolation(Entity& entity, ViolationType type);

    etl::array<Entity, MAX_ENTITIES> _entities{};
    uint16_t _entityCount{0U};
    ViolationCallback _violationCallback{};
};

} // namespace timingprotection
