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
 * \ingroup idsm
 */

#pragma once

#include <etl/array.h>
#include <etl/delegate.h>
#include <etl/queue.h>
#include <etl/string.h>
#include <cstddef>
#include <cstdint>

namespace idsm
{

/// Maximum number of security events that can be registered.
static constexpr size_t MAX_EVENTS               = 32U;
/// Maximum number of reports waiting for delivery to the sink.
static constexpr size_t MAX_PENDING              = 16U;
/// Maximum length of the optional event context string.
static constexpr size_t MAX_CONTEXT_LENGTH       = 32U;
/// Event id 0 is reserved and never identifies a valid event.
static constexpr uint32_t INVALID_EVENT_ID       = 0U;
/// Default rate-limit window in milliseconds.
static constexpr uint32_t DEFAULT_RATE_WINDOW_MS = 1000U;

/// Event severity, ordered from lowest to highest.
enum class Severity : uint8_t
{
    Info     = 0U,
    Warning  = 1U,
    Minor    = 2U,
    Major    = 3U,
    Critical = 4U
};

/// Source which detected a security event.
enum class EventSource : uint8_t
{
    Can = 0U,
    Lin,
    Eth,
    Diag,
    Internal,
    Auth,
    Other
};

/// A security event reported to the IdsM.
struct SecurityEvent
{
    uint32_t id{INVALID_EVENT_ID};
    Severity severity{Severity::Info};
    EventSource source{EventSource::Other};
    uint32_t timestampMs{0U};
    etl::string<MAX_CONTEXT_LENGTH> context{};
};

/// Static configuration of a security event.
struct EventDefinition
{
    uint32_t id{INVALID_EVENT_ID};
    Severity severity{Severity::Info};
    EventSource source{EventSource::Other};
    bool enabled{true};
    /// Maximum reports per window. 0 disables rate limiting.
    uint32_t maxReportsPerWindow{0U};
    uint32_t windowMs{DEFAULT_RATE_WINDOW_MS};
};

/// Per-event aggregation counters.
struct EventCounters
{
    /// Number of report attempts for the event.
    uint32_t total{0U};
    /// Reports rejected by the enable state or severity threshold.
    uint32_t filtered{0U};
    /// Reports rejected by rate limiting.
    uint32_t rateLimited{0U};
    /// Reports enqueued for delivery.
    uint32_t reported{0U};
    /// Reports dropped because the pending queue was full.
    uint32_t dropped{0U};
};

/// Intrusion Detection System Manager: event registry, filtering,
/// aggregation and bounded reporting.
///
/// The registered definition is authoritative for filtering: the enable state
/// and severity threshold are evaluated against the definition of the event id,
/// not against the fields carried by a SecurityEvent. The event fields
/// (severity, source, context) are forwarded to the sink unchanged.
class Idsm final
{
public:
    /// Sink which receives drained reports. The reference passed to the sink is
    /// only valid for the duration of the call.
    using ReportSink = etl::delegate<void(SecurityEvent const&)>;

    Idsm()  = default;
    ~Idsm() = default;

    Idsm(Idsm const&)            = delete;
    Idsm& operator=(Idsm const&) = delete;

    /// Register a security event.
    /// Rejects invalid ids, severities and sources as well as duplicate ids and
    /// registration beyond MAX_EVENTS.
    /// \req SYS-IDS-001 Bounded event definition registry with validation.
    bool defineEvent(uint32_t id, Severity severity, EventSource source, bool enabled = true);
    bool defineEvent(EventDefinition const& definition);

    bool isEventDefined(uint32_t id) const;
    EventDefinition const* getEventDefinition(uint32_t id) const;
    size_t getEventCount() const;

    /// Enable or disable reporting of a registered event.
    bool setEventEnabled(uint32_t id, bool enabled);
    bool isEventEnabled(uint32_t id) const;

    /// Global minimum severity. Events below the threshold are filtered.
    void setMinSeverity(Severity severity);
    Severity getMinSeverity() const;

    /// Configure rate limiting for an event. \p maxReportsPerWindow == 0
    /// disables rate limiting. A window of 0 with a non-zero limit is rejected.
    bool setRateLimit(
        uint32_t id, uint32_t maxReportsPerWindow, uint32_t windowMs = DEFAULT_RATE_WINDOW_MS);

    /// Check whether a report of \p id would currently pass filtering and rate
    /// limiting. Does not consume rate-limit budget.
    bool isEventAllowed(uint32_t id, uint32_t nowMs) const;

    /// Register the sink used by mainFunction to deliver reports.
    void setSink(ReportSink sink);

    /// Filter and enqueue a report for delivery. The timestamp of the event is
    /// used for rate limiting. Returns true when the report was enqueued.
    /// \req SYS-IDS-002 Filter, rate-limit and aggregate security events.
    bool report(SecurityEvent const& event);

    /// Deliver pending reports to the sink and expire elapsed rate-limit
    /// windows. Reports stay queued while no sink is registered.
    void mainFunction(uint32_t nowMs);

    EventCounters getCounter(uint32_t id) const;
    bool resetCounter(uint32_t id);
    void resetCounters();

    size_t getPendingCount() const;
    /// Number of reports dropped because the pending queue was full.
    uint32_t getDroppedReportCount() const;

private:
    struct EventState
    {
        EventDefinition definition{};
        EventCounters counters{};
        uint32_t windowStartMs{0U};
        uint32_t windowCount{0U};
        bool used{false};
    };

    EventState* find(uint32_t id);
    EventState const* find(uint32_t id) const;
    EventState* allocate();
    bool rateLimitAllows(EventState const& state, uint32_t nowMs) const;

    etl::array<EventState, MAX_EVENTS> events_{};
    etl::queue<SecurityEvent, MAX_PENDING> pending_{};
    ReportSink sink_{};
    Severity minSeverity_{Severity::Info};
    uint32_t droppedReports_{0U};
};

} // namespace idsm
