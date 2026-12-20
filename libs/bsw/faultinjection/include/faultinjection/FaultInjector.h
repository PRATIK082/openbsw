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
 * \ingroup faultinjection
 *
 * Bounded fault injection for tests and integration scenarios.
 *
 * The injector stores a fixed number of named faults. Code under test asks
 * whether a fault is pending at a fault point; tests arm the fault with a
 * one-shot, multi-shot or permanent injection. No memory is allocated after
 * construction.
 */

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace faultinjection
{

/// Identifier of a fault registered with a FaultInjector.
using FaultId = std::uint32_t;

/// Returned by defineFault() when the fault could not be registered.
static constexpr FaultId INVALID_FAULT_ID = 0xFFFFFFFFU;

/// Maximum stored length of a fault name, excluding the terminator.
static constexpr std::size_t MAX_FAULT_NAME_LEN = 32U;

/// Remaining count reported by getRemainingCount() for permanent faults.
static constexpr std::uint16_t PERMANENT_REMAINING = 0xFFFFU;

/**
 * Bounded fault injector.
 *
 * A FaultInjector owns at most MAX_FAULTS fault definitions. Injections are
 * either counted (consumed once per fault point) or permanent (consumed any
 * number of times until cleared).
 *
 * The injector is not thread-safe; callers must provide external
 * synchronisation when it is shared between interrupt and task context.
 */
class FaultInjector
{
public:
    static constexpr std::size_t MAX_FAULTS = 32U;

    /// Process-wide injector used by production code.
    static FaultInjector& instance();

    FaultInjector()  = default;
    ~FaultInjector() = default;

    FaultInjector(FaultInjector const&)            = delete;
    FaultInjector& operator=(FaultInjector const&) = delete;

    /**
     * Registers a fault name.
     *
     * Defining an already registered name returns its existing id. Names are
     * truncated to MAX_FAULT_NAME_LEN characters.
     *
     * \param name non-null fault name
     * \return bounded fault id, or INVALID_FAULT_ID for a null/empty name or
     *         when MAX_FAULTS faults are already defined
     */
    FaultId defineFault(char const* name);

    /**
     * Arms a counted injection.
     *
     * Replaces any pending count of the fault. count == 0 disarms it. A
     * permanent fault stays permanent and is left unchanged.
     *
     * \return true when \p id refers to a defined fault
     */
    bool inject(FaultId id, std::uint16_t count);

    /// Arms a permanent injection. Returns false for an unknown id.
    bool injectPermanent(FaultId id);

    /// Removes pending and permanent injections of a fault, keeping its definition.
    bool clear(FaultId id);

    /// True while the fault has a pending count or is permanent.
    bool isInjected(FaultId id) const;

    /**
     * Evaluates a fault point.
     *
     * A counted injection returns true once per pending occurrence and
     * decrements its count. A permanent injection always returns true.
     *
     * \return true when the fault fired
     */
    bool consume(FaultId id);

    /// Pending occurrences; PERMANENT_REMAINING for permanent faults, 0 for unknown ids.
    std::uint16_t getRemainingCount(FaultId id) const;

    /// Drops all definitions and injection state.
    void reset();

private:
    struct Slot
    {
        std::array<char, MAX_FAULT_NAME_LEN + 1U> name{};
        std::uint16_t remaining{0U};
        bool permanent{false};
        bool defined{false};
    };

    bool isValid(FaultId id) const;
    Slot* slot(FaultId id);
    Slot const* slot(FaultId id) const;

    std::array<Slot, MAX_FAULTS> _slots{};
    std::size_t _definedCount{0U};
};

/**
 * Fault point helper for code under test.
 *
 * Returns true when the fault fires at this point. Deliberately a plain
 * function so the control flow stays visible at the call site.
 */
inline bool faultPoint(FaultInjector& injector, FaultId id) { return injector.consume(id); }

} // namespace faultinjection
