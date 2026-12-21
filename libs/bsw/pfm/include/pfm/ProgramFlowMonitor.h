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
 * \ingroup pfm
 * \req SYS-MW-009 Program flow checkpoint monitoring.
 * \trace TEST: ProgramFlowMonitorTest (libs/bsw/pfm/test)
 */

#pragma once

#include <cstddef>
#include <cstdint>

#include <etl/array.h>
#include <etl/delegate.h>

namespace pfm
{

/// Maximum number of checkpoints in the graph (also bounds the predecessor mask).
static constexpr size_t MAX_CHECKPOINTS = 32U;
/// Maximum number of independent runtime contexts (tasks, ISRs, ...).
static constexpr size_t MAX_CONTEXTS = 8U;

using CheckpointId = uint32_t;
using ContextId    = uint32_t;

static constexpr CheckpointId INVALID_CHECKPOINT = 0xFFFFFFFFU;
static constexpr ContextId INVALID_CONTEXT       = 0xFFFFFFFFU;

/// Kind of program-flow error.
enum class ErrorType : uint8_t
{
    /// The reported checkpoint is not part of the configured graph.
    UnknownCheckpoint,
    /// The checkpoint is known but is not an allowed successor of the current one.
    UnexpectedCheckpoint,
    /// The maximum interval of the current checkpoint expired.
    DeadlineMissed
};

/// Diagnostic information passed to the error callback and the recovery action.
struct ErrorInfo
{
    ContextId context{INVALID_CONTEXT};
    ErrorType type{ErrorType::UnexpectedCheckpoint};
    /// Checkpoint that was expected (current checkpoint, INVALID if not started).
    CheckpointId expected{INVALID_CHECKPOINT};
    /// Checkpoint that was actually reported (INVALID for deadline misses).
    CheckpointId actual{INVALID_CHECKPOINT};
    uint32_t timestampMs{0U};
};

using ErrorCallback = etl::delegate<void(ErrorInfo const&)>;
/// Optional no-argument recovery action, e.g. a ModeArbiter action.
using RecoveryAction = etl::delegate<void()>;

/// Static checkpoint descriptor.
struct CheckpointConfig
{
    CheckpointId id{0U};
    /// Bit i allows the checkpoint registered in slot i as a predecessor.
    /// Use addTransition() to build the graph without dealing with slot indices.
    uint32_t allowedPredecessorMask{0U};
    /// Maximum time (ms) until the next checkpoint is reported (0 = disabled).
    uint32_t maxIntervalMs{0U};
};

/// Static runtime-context descriptor.
struct ContextConfig
{
    ContextId id{0U};
    /// Optional entry checkpoint. INVALID_CHECKPOINT accepts any root checkpoint.
    CheckpointId initialCheckpoint{INVALID_CHECKPOINT};
    /// Reset the flow state (not the counters) after a reported error.
    bool resetOnError{false};
};

/**
 * Program-flow monitor / control-flow integrity supervision.
 *
 * A checkpoint graph describes the allowed order of checkpoints. At runtime
 * every context (task, ISR, ...) tracks its own position in that graph; an
 * out-of-order or unknown checkpoint is a violation. Checkpoints may carry a
 * maximum interval which is supervised by mainFunction().
 *
 * The implementation uses fixed-size tables only (no dynamic allocation).
 * It is not internally synchronized: callers reporting from multiple tasks or
 * ISRs must provide locking, or use distinct contexts and report from their
 * owning execution unit.
 */
class ProgramFlowMonitor
{
public:
    static ProgramFlowMonitor& instance();

    ProgramFlowMonitor(ProgramFlowMonitor const&)            = delete;
    ProgramFlowMonitor& operator=(ProgramFlowMonitor const&) = delete;

    /// Remove all checkpoints, contexts and counters. Callbacks are kept.
    void clear();

    // ---- configuration ------------------------------------------------------

    bool addCheckpoint(CheckpointConfig const& config);
    bool addCheckpoint(
        CheckpointId id, uint32_t allowedPredecessorMask = 0U, uint32_t maxIntervalMs = 0U);
    /// Allow the transition \p from -> \p to. Both checkpoints must already exist.
    bool addTransition(CheckpointId from, CheckpointId to);
    bool addContext(ContextConfig const& config);
    bool addContext(ContextId id,
                    CheckpointId initialCheckpoint = INVALID_CHECKPOINT,
                    bool resetOnError = false);

    /// Check that all predecessor masks and entry checkpoints reference known checkpoints.
    bool validateConfiguration() const;

    size_t getCheckpointCount() const { return _checkpointCount; }
    size_t getContextCount() const { return _contextCount; }
    bool hasCheckpoint(CheckpointId id) const;
    bool hasContext(ContextId id) const;

    // ---- runtime ------------------------------------------------------------

    /// Report a checkpoint using the time of the last mainFunction() call.
    bool reportCheckpoint(ContextId context, CheckpointId id);
    /// Report a checkpoint with an explicit timestamp (ms). Returns true if accepted.
    bool reportCheckpoint(ContextId context, CheckpointId id, uint32_t nowMs);
    /// Supervise deadlines; call cyclically with a monotonic millisecond time.
    void mainFunction(uint32_t nowMs);

    // ---- recovery / diagnostics --------------------------------------------

    /// Reset flow state and counters of one context. Returns false for unknown contexts.
    bool reset(ContextId context);
    void resetAll();
    uint32_t getViolationCount(ContextId context) const;
    uint32_t getMissedDeadlineCount(ContextId context) const;
    CheckpointId getCurrentCheckpoint(ContextId context) const;
    bool isDeadlineActive(ContextId context) const;

    // ---- hooks --------------------------------------------------------------

    void setErrorCallback(ErrorCallback callback) { _errorCallback = callback; }
    /// Optional action invoked after every reported error. It can be bound to a
    /// ModeArbiter action without pfm depending on modearbiter.
    void setRecoveryAction(RecoveryAction action) { _recoveryAction = action; }

private:
    ProgramFlowMonitor() = default;

    struct ContextState
    {
        ContextConfig config{};
        CheckpointId currentCheckpoint{INVALID_CHECKPOINT};
        uint32_t lastCheckpointMs{0U};
        uint32_t deadlineMs{0U};
        bool deadlineActive{false};
        uint32_t violationCount{0U};
        uint32_t missedDeadlineCount{0U};
    };

    /// Returns _checkpointCount if not found.
    size_t indexOfCheckpoint(CheckpointId id) const;
    /// Returns _contextCount if not found.
    size_t indexOfContext(ContextId id) const;
    ContextState* findContext(ContextId id);
    ContextState const* findContext(ContextId id) const;
    void reportError(ContextState& context,
                     ErrorType type,
                     CheckpointId expected,
                     CheckpointId actual,
                     uint32_t nowMs);
    static void resetFlowState(ContextState& context);
    static bool isTimeReached(uint32_t nowMs, uint32_t deadlineMs);

    etl::array<CheckpointConfig, MAX_CHECKPOINTS> _checkpoints{};
    size_t _checkpointCount{0U};
    etl::array<ContextState, MAX_CONTEXTS> _contexts{};
    size_t _contextCount{0U};
    uint32_t _nowMs{0U};
    ErrorCallback _errorCallback{};
    RecoveryAction _recoveryAction{};
};

} // namespace pfm
