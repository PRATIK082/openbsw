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

#pragma once

#include <modearbiter/ModeArbiter.h>

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace safestate
{

/**
 * Safe-state handling on top of the ECU mode infrastructure.
 *
 * The manager is a thin policy layer around modearbiter::ModeArbiter (which in
 * turn drives ecumode::CommStateManagerPhase5):
 *
 * - enterSafeState(reason) requests the safe ECU mode and runs the actions
 *   registered for that reason exactly once per entry;
 * - exitSafeState() is only allowed when the recovery condition of the active
 *   reason (or the default condition) returns true, and requests NORMAL;
 * - mainFunction(nowMs) re-asserts the safe mode while the state is latched and
 *   leaves it once recovery has been confirmed.
 *
 * It is not internally synchronized: callers from multiple tasks must provide
 * locking.
 *
 * \req SYS-SAFESTATE-001 Enter/leave safe state through the ECU mode manager.
 * \req SYS-SAFESTATE-002 Per-reason safe-state actions, run once per entry.
 * \req SYS-SAFESTATE-003 Recovery-condition-gated exit with entry/exit counters.
 * \trace TEST: SafeStateManagerTest (libs/bsw/safestate/test)
 */
class SafeStateManager
{
public:
    using ActionHandler     = std::function<void()>;
    using RecoveryCondition = std::function<bool()>;

    /// ecu mode used while the safe state is active. ecumode has no dedicated
    /// LIMP_HOME/SAFE mode, so STANDBY is the closest existing value: it stops
    /// the signal gateway while keeping the ECU available for diagnostics and
    /// a controlled recovery. NORMAL is restored when the safe state is left.
    static constexpr ::modearbiter::EcuMode SAFE_ECU_MODE   = ::modearbiter::EcuMode::STANDBY;
    static constexpr ::modearbiter::EcuMode NORMAL_ECU_MODE = ::modearbiter::EcuMode::NORMAL;

    /// ModeArbiter action that enters the safe state (reason = action name).
    static constexpr char const* MODE_ACTION_ENTER = "SAFE_STATE_ENTER";
    /// ModeArbiter action that tries to leave the safe state.
    static constexpr char const* MODE_ACTION_EXIT  = "SAFE_STATE_EXIT";

    static SafeStateManager& getInstance();

    explicit SafeStateManager(
        modearbiter::ModeArbiter& modeArbiter = modearbiter::ModeArbiter::getInstance());
    ~SafeStateManager() = default;

    SafeStateManager(SafeStateManager const&)            = delete;
    SafeStateManager& operator=(SafeStateManager const&) = delete;

    /// Reset runtime state, registered actions, reason lists and conditions.
    void clear();

    // ---- configuration ------------------------------------------------------

    /// Register a named action; a repeated name replaces the previous handler.
    void registerSafeStateAction(std::string const& name, ActionHandler handler);
    /// Remove a named action. Returns false if it was not registered.
    bool unregisterSafeStateAction(std::string const& name);
    bool hasSafeStateAction(std::string const& name) const;

    /// Replace the ordered action list run when \p reason is entered.
    void setReasonActions(std::string const& reason, std::vector<std::string> const& actionNames);
    /// Append one action name to the list of \p reason.
    void addReasonAction(std::string const& reason, std::string const& actionName);
    std::vector<std::string> getReasonActions(std::string const& reason) const;

    /// Recovery condition for one reason; overrides the default condition.
    void setRecoveryCondition(std::string const& reason, RecoveryCondition condition);
    /// Fallback recovery condition for reasons without their own condition.
    void setDefaultRecoveryCondition(RecoveryCondition condition);
    /// Minimum time the recovery condition must stay true before
    /// mainFunction() leaves the safe state (0 = leave on the first tick).
    void setRecoveryConfirmationTime(uint32_t ms);

    // ---- runtime ------------------------------------------------------------

    /// Request the safe ECU mode and run the actions of \p reason once.
    /// Returns true if a new safe-state entry was performed; false for an empty
    /// reason or if the safe state is already active (the first reason wins).
    /// An unknown reason still enters the safe state (fail-safe), it just runs
    /// no actions.
    bool enterSafeState(std::string const& reason);

    /// Leave the safe state if the recovery condition allows it, restoring
    /// NORMAL. Returns false if inactive or if recovery is not allowed; in the
    /// latter case the safe mode stays asserted.
    bool exitSafeState();

    bool isSafeStateActive() const;
    std::string const& getSafeStateReason() const;
    /// True if a recovery condition is registered for the active reason and
    /// currently returns true.
    bool isRecoveryAllowed() const;

    uint32_t getEntryCount() const;
    uint32_t getExitCount() const;

    /// Cyclic tick (millisecond time base). Leaves the safe state after a
    /// confirmed recovery, otherwise re-asserts the safe ECU mode.
    void mainFunction(uint32_t nowMs);

    // ---- ModeArbiter wiring -------------------------------------------------

    /// Registers MODE_ACTION_ENTER / MODE_ACTION_EXIT on the ModeArbiter so
    /// mode rules or per-mode action lists can drive the safe state. The
    /// handlers capture this manager and must not outlive it.
    void registerModeArbiterActions();

    modearbiter::ModeArbiter& getModeArbiter() const;

private:
    void runActions(std::string const& reason);
    void requestSafeModeIfNeeded();

    modearbiter::ModeArbiter* m_modeArbiter;

    std::map<std::string, ActionHandler> m_actionHandlers;
    std::map<std::string, std::vector<std::string>> m_reasonActions;
    std::map<std::string, RecoveryCondition> m_recoveryConditions;
    RecoveryCondition m_defaultRecoveryCondition;

    bool m_active = false;
    std::string m_reason;
    uint32_t m_entryCount = 0U;
    uint32_t m_exitCount  = 0U;

    uint32_t m_recoveryConfirmationTimeMs = 0U;
    bool m_recoveryPending                = false;
    uint32_t m_recoveryPendingSinceMs     = 0U;
};

} // namespace safestate
