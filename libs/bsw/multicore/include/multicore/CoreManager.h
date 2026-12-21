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
 * \ingroup multicore
 * \req SYS-MW-006 Multi-core lifecycle and heartbeat supervision.
 * \trace TEST: CoreManagerTest (libs/bsw/multicore/test)
 */

#pragma once

#include <cstddef>
#include <cstdint>

namespace multicore
{

/// Identifier of a core inside a multi-core ECU.
using CoreId = std::uint8_t;

/// Lifecycle state of a single core.
enum class CoreState : std::uint8_t
{
    Offline, ///< Core is not started, or was stopped.
    Booting, ///< Start was requested, the core has not signaled a completed boot yet.
    Running, ///< Core booted and is executing.
    Halted,  ///< Core was stopped on request.
    Failed,  ///< Core failed to start, or its heartbeat timed out.
};

/// Aggregate lifecycle state of all registered cores of an ECU.
enum class EcuState : std::uint8_t
{
    Offline,  ///< No core is registered, or all registered cores are offline.
    Startup,  ///< At least one core is booting, none failed.
    Running,  ///< All registered cores are running.
    Mixed,    ///< Registered cores are in different states.
    Shutdown, ///< All registered cores are halted.
    Failed,   ///< At least one core failed.
};

/// Platform abstraction for starting and stopping cores.
///
/// Platforms provide the real implementation (for example via a reset
/// controller); unit tests use a mock.
class ICoreLauncher
{
public:
    virtual ~ICoreLauncher() = default;

    /// Start the core with the given id. Returns true if the request was accepted.
    virtual bool start(CoreId core) = 0;

    /// Request the core with the given id to stop. Returns true if the request was accepted.
    virtual bool requestStop(CoreId core) = 0;
};

/// Manages the lifecycle of the cores of a multi-core ECU.
///
/// Cores are registered once at startup with a bounded, fixed-size table
/// (no dynamic memory). Start and stop requests are handed to an optional
/// ICoreLauncher from mainFunction(), which also supervises the heartbeats
/// of running cores.
///
/// \note Not thread-safe. It is intended to be driven from a single BSW
/// context; cross-core communication belongs in CrossCoreQueue.
class CoreManager
{
public:
    static constexpr CoreId INVALID_CORE_ID = 0xFFU;
    static constexpr CoreId MAX_CORES       = 8U;

    static constexpr std::uint32_t DEFAULT_HEARTBEAT_TIMEOUT_MS = 1000U;
    static constexpr std::size_t MAX_CORE_NAME_LENGTH           = 16U;

    /// \param launcher optional platform launcher, may be nullptr.
    /// \param heartbeatTimeoutMs timeout after which a running core without
    ///        a heartbeat is considered failed.
    explicit CoreManager(
        ICoreLauncher* launcher          = nullptr,
        std::uint32_t heartbeatTimeoutMs = DEFAULT_HEARTBEAT_TIMEOUT_MS);

    /// Register a core. Rejects invalid ids, duplicate ids, names that are
    /// too long, and registration when the table is full.
    bool registerCore(CoreId id, char const* name);

    bool isRegistered(CoreId id) const;
    std::uint8_t getRegisteredCoreCount() const;

    /// Request a start of the core: moves Offline/Halted/Failed to Booting and
    /// queues the launcher call for the next mainFunction().
    bool startCore(CoreId id);

    /// Signal that the core completed its boot: Booting to Running.
    bool notifyBooted(CoreId id);

    /// Request a stop of the core. The launcher call and the transition to
    /// Halted are processed by the next mainFunction().
    bool requestStop(CoreId id);

    /// Force the state of a core, e.g. from platform-specific code.
    bool setState(CoreId id, CoreState state);

    CoreState getState(CoreId id) const;
    bool isRunning(CoreId id) const;

    /// Name of the core, or "" for an unregistered core.
    char const* getName(CoreId id) const;

    /// Report a heartbeat of the core using the time of the last mainFunction().
    bool notifyAlive(CoreId id);

    /// Report a heartbeat of the core at the given time.
    bool notifyAlive(CoreId id, std::uint32_t nowMs);

    /// Cyclic processing: executes pending start/stop requests and detects
    /// running cores whose heartbeat is older than the configured timeout.
    /// \param nowMs monotonic time in milliseconds, may wrap around.
    void mainFunction(std::uint32_t nowMs);

    void setHeartbeatTimeoutMs(std::uint32_t timeoutMs);
    std::uint32_t getHeartbeatTimeoutMs() const;

    std::uint8_t countByState(CoreState state) const;

    /// Number of registered cores that are powered up (Booting or Running).
    std::uint8_t getActiveCoreCount() const;

    /// Aggregate state over all registered cores.
    EcuState getEcuState() const;

    std::uint32_t getHeartbeatCount(CoreId id) const;
    std::uint32_t getStartRequestCount(CoreId id) const;
    std::uint32_t getStopRequestCount(CoreId id) const;

    /// Number of transitions of the core into the Failed state.
    std::uint32_t getFailureCount(CoreId id) const;

private:
    struct CoreSlot
    {
        bool registered                      = false;
        bool startPending                    = false;
        bool stopPending                     = false;
        bool heartbeatSeen                   = false;
        CoreId id                            = INVALID_CORE_ID;
        CoreState state                      = CoreState::Offline;
        char name[MAX_CORE_NAME_LENGTH + 1U] = {};
        std::uint32_t lastHeartbeatMs        = 0U;
        std::uint32_t heartbeatCount         = 0U;
        std::uint32_t startRequestCount      = 0U;
        std::uint32_t stopRequestCount       = 0U;
        std::uint32_t failureCount           = 0U;
    };

    CoreSlot* findCore(CoreId id);
    CoreSlot const* findCore(CoreId id) const;
    void transitionTo(CoreSlot& slot, CoreState state);

    ICoreLauncher* launcher_;
    std::uint32_t heartbeatTimeoutMs_;
    std::uint32_t nowMs_       = 0U;
    CoreSlot cores_[MAX_CORES] = {};
};

} // namespace multicore
