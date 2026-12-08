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

#include <etl/vector.h>
#include <gtest/gtest.h>

namespace
{

constexpr uint32_t EVENT_ID       = 0x100U;
constexpr uint32_t OTHER_EVENT_ID = 0x101U;

idsm::SecurityEvent
makeEvent(uint32_t id, uint32_t timestampMs, idsm::Severity severity = idsm::Severity::Major)
{
    idsm::SecurityEvent event{};
    event.id          = id;
    event.severity    = severity;
    event.source      = idsm::EventSource::Can;
    event.timestampMs = timestampMs;
    return event;
}

/// Sink which records every delivered report for later inspection.
struct ReportCollector
{
    etl::vector<idsm::SecurityEvent, 32U> events{};

    void operator()(idsm::SecurityEvent const& event) { events.push_back(event); }
};

} // namespace

TEST(IdsmRegistryTest, DefineEventStoresDefinition)
{
    idsm::Idsm idsm;
    ASSERT_TRUE(idsm.defineEvent(EVENT_ID, idsm::Severity::Major, idsm::EventSource::Eth));
    EXPECT_TRUE(idsm.isEventDefined(EVENT_ID));
    EXPECT_EQ(idsm.getEventCount(), 1U);

    idsm::EventDefinition const* definition = idsm.getEventDefinition(EVENT_ID);
    ASSERT_NE(definition, nullptr);
    EXPECT_EQ(definition->id, EVENT_ID);
    EXPECT_EQ(static_cast<int>(definition->severity), static_cast<int>(idsm::Severity::Major));
    EXPECT_EQ(static_cast<int>(definition->source), static_cast<int>(idsm::EventSource::Eth));
    EXPECT_TRUE(definition->enabled);
    EXPECT_EQ(definition->maxReportsPerWindow, 0U);
    EXPECT_EQ(idsm.getEventDefinition(OTHER_EVENT_ID), nullptr);
}

TEST(IdsmRegistryTest, DefineEventRejectsInvalidId)
{
    idsm::Idsm idsm;
    EXPECT_FALSE(
        idsm.defineEvent(idsm::INVALID_EVENT_ID, idsm::Severity::Info, idsm::EventSource::Other));
    EXPECT_EQ(idsm.getEventCount(), 0U);
}

TEST(IdsmRegistryTest, DefineEventRejectsDuplicateId)
{
    idsm::Idsm idsm;
    ASSERT_TRUE(idsm.defineEvent(EVENT_ID, idsm::Severity::Info, idsm::EventSource::Can));
    EXPECT_FALSE(idsm.defineEvent(EVENT_ID, idsm::Severity::Critical, idsm::EventSource::Eth));
    EXPECT_EQ(idsm.getEventCount(), 1U);

    idsm::EventDefinition const* definition = idsm.getEventDefinition(EVENT_ID);
    ASSERT_NE(definition, nullptr);
    EXPECT_EQ(static_cast<int>(definition->severity), static_cast<int>(idsm::Severity::Info));
}

TEST(IdsmRegistryTest, DefineEventRejectsRegistryOverflow)
{
    idsm::Idsm idsm;
    uint32_t const maxEvents = static_cast<uint32_t>(idsm::MAX_EVENTS);
    for (uint32_t i = 1U; i <= maxEvents; ++i)
    {
        ASSERT_TRUE(idsm.defineEvent(i, idsm::Severity::Info, idsm::EventSource::Other));
    }
    EXPECT_EQ(idsm.getEventCount(), idsm::MAX_EVENTS);
    EXPECT_FALSE(idsm.defineEvent(maxEvents + 1U, idsm::Severity::Info, idsm::EventSource::Other));
    EXPECT_EQ(idsm.getEventCount(), idsm::MAX_EVENTS);
}

TEST(IdsmRegistryTest, DefineEventRejectsInvalidSeverityAndSource)
{
    idsm::Idsm idsm;
    auto const invalidSeverity = static_cast<idsm::Severity>(5U);
    auto const invalidSource   = static_cast<idsm::EventSource>(7U);
    EXPECT_FALSE(idsm.defineEvent(1U, invalidSeverity, idsm::EventSource::Can));
    EXPECT_FALSE(idsm.defineEvent(2U, idsm::Severity::Info, invalidSource));
    EXPECT_EQ(idsm.getEventCount(), 0U);
}

TEST(IdsmRegistryTest, DefineEventRejectsRateLimitWithoutWindow)
{
    idsm::Idsm idsm;
    idsm::EventDefinition definition{};
    definition.id                  = EVENT_ID;
    definition.maxReportsPerWindow = 3U;
    definition.windowMs            = 0U;
    EXPECT_FALSE(idsm.defineEvent(definition));

    definition.windowMs = 100U;
    EXPECT_TRUE(idsm.defineEvent(definition));
}

TEST(IdsmFilterTest, DisabledEventIsFiltered)
{
    idsm::Idsm idsm;
    ASSERT_TRUE(idsm.defineEvent(EVENT_ID, idsm::Severity::Major, idsm::EventSource::Can, false));
    EXPECT_FALSE(idsm.report(makeEvent(EVENT_ID, 0U)));
    EXPECT_EQ(idsm.getPendingCount(), 0U);

    idsm::EventCounters const counters = idsm.getCounter(EVENT_ID);
    EXPECT_EQ(counters.total, 1U);
    EXPECT_EQ(counters.filtered, 1U);
    EXPECT_EQ(counters.reported, 0U);
}

TEST(IdsmFilterTest, SetEventEnabledTogglesFiltering)
{
    idsm::Idsm idsm;
    ASSERT_TRUE(idsm.defineEvent(EVENT_ID, idsm::Severity::Major, idsm::EventSource::Can));

    ASSERT_TRUE(idsm.setEventEnabled(EVENT_ID, false));
    EXPECT_FALSE(idsm.isEventEnabled(EVENT_ID));
    EXPECT_FALSE(idsm.report(makeEvent(EVENT_ID, 0U)));

    ASSERT_TRUE(idsm.setEventEnabled(EVENT_ID, true));
    EXPECT_TRUE(idsm.isEventEnabled(EVENT_ID));
    EXPECT_TRUE(idsm.report(makeEvent(EVENT_ID, 1U)));
    EXPECT_EQ(idsm.getPendingCount(), 1U);

    EXPECT_FALSE(idsm.setEventEnabled(OTHER_EVENT_ID, true));
}

TEST(IdsmFilterTest, MinSeverityThresholdFiltersLowerSeverity)
{
    idsm::Idsm idsm;
    ASSERT_TRUE(idsm.defineEvent(1U, idsm::Severity::Info, idsm::EventSource::Internal));
    ASSERT_TRUE(idsm.defineEvent(2U, idsm::Severity::Minor, idsm::EventSource::Internal));
    ASSERT_TRUE(idsm.defineEvent(3U, idsm::Severity::Critical, idsm::EventSource::Internal));

    idsm.setMinSeverity(idsm::Severity::Minor);
    EXPECT_EQ(static_cast<int>(idsm.getMinSeverity()), static_cast<int>(idsm::Severity::Minor));

    EXPECT_FALSE(idsm.isEventAllowed(1U, 0U));
    EXPECT_TRUE(idsm.isEventAllowed(2U, 0U));
    EXPECT_TRUE(idsm.isEventAllowed(3U, 0U));

    EXPECT_FALSE(idsm.report(makeEvent(1U, 0U)));
    EXPECT_TRUE(idsm.report(makeEvent(2U, 0U)));
    EXPECT_TRUE(idsm.report(makeEvent(3U, 0U)));

    EXPECT_EQ(idsm.getCounter(1U).filtered, 1U);
    EXPECT_EQ(idsm.getCounter(2U).reported, 1U);
    EXPECT_EQ(idsm.getCounter(3U).reported, 1U);
}

TEST(IdsmFilterTest, InvalidMinSeverityIsIgnored)
{
    idsm::Idsm idsm;
    idsm.setMinSeverity(idsm::Severity::Major);
    idsm.setMinSeverity(static_cast<idsm::Severity>(42U));
    EXPECT_EQ(static_cast<int>(idsm.getMinSeverity()), static_cast<int>(idsm::Severity::Major));
}

TEST(IdsmRateLimitTest, LimitsReportsPerWindow)
{
    idsm::Idsm idsm;
    ASSERT_TRUE(idsm.defineEvent(EVENT_ID, idsm::Severity::Major, idsm::EventSource::Can));
    ASSERT_TRUE(idsm.setRateLimit(EVENT_ID, 2U, 1000U));

    EXPECT_TRUE(idsm.report(makeEvent(EVENT_ID, 0U)));
    EXPECT_TRUE(idsm.report(makeEvent(EVENT_ID, 100U)));
    EXPECT_FALSE(idsm.report(makeEvent(EVENT_ID, 200U)));
    EXPECT_EQ(idsm.getCounter(EVENT_ID).rateLimited, 1U);

    // A new window starts once the configured window has elapsed.
    EXPECT_TRUE(idsm.report(makeEvent(EVENT_ID, 1000U)));
    EXPECT_TRUE(idsm.report(makeEvent(EVENT_ID, 1100U)));
    EXPECT_FALSE(idsm.report(makeEvent(EVENT_ID, 1200U)));
}

TEST(IdsmRateLimitTest, IsWrapSafe)
{
    idsm::Idsm idsm;
    ASSERT_TRUE(idsm.defineEvent(EVENT_ID, idsm::Severity::Major, idsm::EventSource::Can));
    ASSERT_TRUE(idsm.setRateLimit(EVENT_ID, 1U, 1000U));

    constexpr uint32_t START = 0xFFFFFFF0U;
    EXPECT_TRUE(idsm.report(makeEvent(EVENT_ID, START)));
    EXPECT_FALSE(idsm.report(makeEvent(EVENT_ID, START + 5U)));
    // Timestamp wrapped around: elapsed is still only 32 ms.
    EXPECT_FALSE(idsm.report(makeEvent(EVENT_ID, 0x10U)));
    // Window elapsed across the rollover boundary.
    EXPECT_TRUE(idsm.report(makeEvent(EVENT_ID, START + 1000U)));
}

TEST(IdsmRateLimitTest, IsEventAllowedDoesNotConsumeBudget)
{
    idsm::Idsm idsm;
    ASSERT_TRUE(idsm.defineEvent(EVENT_ID, idsm::Severity::Info, idsm::EventSource::Auth));
    ASSERT_TRUE(idsm.setRateLimit(EVENT_ID, 1U, 100U));

    EXPECT_TRUE(idsm.isEventAllowed(EVENT_ID, 0U));
    EXPECT_TRUE(idsm.isEventAllowed(EVENT_ID, 0U));
    EXPECT_TRUE(idsm.report(makeEvent(EVENT_ID, 0U)));
    EXPECT_FALSE(idsm.isEventAllowed(EVENT_ID, 0U));
    EXPECT_TRUE(idsm.isEventAllowed(EVENT_ID, 100U));
}

TEST(IdsmRateLimitTest, MainFunctionExpiresWindow)
{
    idsm::Idsm idsm;
    ASSERT_TRUE(idsm.defineEvent(EVENT_ID, idsm::Severity::Major, idsm::EventSource::Can));
    ASSERT_TRUE(idsm.setRateLimit(EVENT_ID, 1U, 500U));

    EXPECT_TRUE(idsm.report(makeEvent(EVENT_ID, 100U)));
    EXPECT_FALSE(idsm.isEventAllowed(EVENT_ID, 200U));

    idsm.mainFunction(600U);
    EXPECT_TRUE(idsm.isEventAllowed(EVENT_ID, 600U));
    EXPECT_TRUE(idsm.report(makeEvent(EVENT_ID, 600U)));
}

TEST(IdsmRateLimitTest, SetRateLimitValidatesInput)
{
    idsm::Idsm idsm;
    ASSERT_TRUE(idsm.defineEvent(EVENT_ID, idsm::Severity::Major, idsm::EventSource::Can));
    EXPECT_FALSE(idsm.setRateLimit(EVENT_ID, 2U, 0U));
    EXPECT_FALSE(idsm.setRateLimit(OTHER_EVENT_ID, 2U, 100U));
    EXPECT_TRUE(idsm.setRateLimit(EVENT_ID, 0U, 0U));
}

TEST(IdsmAggregationTest, CountersTrackAllOutcomes)
{
    idsm::Idsm idsm;
    ASSERT_TRUE(idsm.defineEvent(EVENT_ID, idsm::Severity::Major, idsm::EventSource::Can));
    ASSERT_TRUE(idsm.setRateLimit(EVENT_ID, 1U, 1000U));

    EXPECT_TRUE(idsm.report(makeEvent(EVENT_ID, 0U)));
    EXPECT_FALSE(idsm.report(makeEvent(EVENT_ID, 10U)));
    ASSERT_TRUE(idsm.setEventEnabled(EVENT_ID, false));
    EXPECT_FALSE(idsm.report(makeEvent(EVENT_ID, 20U)));
    ASSERT_TRUE(idsm.setEventEnabled(EVENT_ID, true));

    idsm::EventCounters const counters = idsm.getCounter(EVENT_ID);
    EXPECT_EQ(counters.total, 3U);
    EXPECT_EQ(counters.filtered, 1U);
    EXPECT_EQ(counters.rateLimited, 1U);
    EXPECT_EQ(counters.reported, 1U);
    EXPECT_EQ(counters.dropped, 0U);
    EXPECT_EQ(
        counters.total,
        counters.filtered + counters.rateLimited + counters.reported + counters.dropped);
}

TEST(IdsmAggregationTest, UnknownEventHasZeroCounters)
{
    idsm::Idsm idsm;
    idsm::EventCounters const counters = idsm.getCounter(EVENT_ID);
    EXPECT_EQ(counters.total, 0U);
    EXPECT_EQ(counters.filtered, 0U);
    EXPECT_EQ(counters.rateLimited, 0U);
    EXPECT_EQ(counters.reported, 0U);
    EXPECT_EQ(counters.dropped, 0U);
}

TEST(IdsmAggregationTest, ResetCounterClearsCounters)
{
    idsm::Idsm idsm;
    ASSERT_TRUE(idsm.defineEvent(EVENT_ID, idsm::Severity::Major, idsm::EventSource::Can));
    ASSERT_TRUE(idsm.report(makeEvent(EVENT_ID, 0U)));
    EXPECT_EQ(idsm.getCounter(EVENT_ID).total, 1U);

    EXPECT_TRUE(idsm.resetCounter(EVENT_ID));
    idsm::EventCounters const counters = idsm.getCounter(EVENT_ID);
    EXPECT_EQ(counters.total, 0U);
    EXPECT_EQ(counters.reported, 0U);

    EXPECT_FALSE(idsm.resetCounter(OTHER_EVENT_ID));
}

TEST(IdsmAggregationTest, ResetCountersClearsAllEvents)
{
    idsm::Idsm idsm;
    ASSERT_TRUE(idsm.defineEvent(1U, idsm::Severity::Info, idsm::EventSource::Other));
    ASSERT_TRUE(idsm.defineEvent(2U, idsm::Severity::Major, idsm::EventSource::Other));
    ASSERT_TRUE(idsm.report(makeEvent(1U, 0U, idsm::Severity::Info)));
    ASSERT_TRUE(idsm.report(makeEvent(2U, 0U)));

    idsm.resetCounters();
    EXPECT_EQ(idsm.getCounter(1U).total, 0U);
    EXPECT_EQ(idsm.getCounter(2U).total, 0U);
}

TEST(IdsmQualifierTest, UnknownEventIsNotAllowed)
{
    idsm::Idsm idsm;
    EXPECT_FALSE(idsm.isEventAllowed(EVENT_ID, 0U));
}

TEST(IdsmQualifierTest, DisabledEventIsNotAllowed)
{
    idsm::Idsm idsm;
    ASSERT_TRUE(idsm.defineEvent(EVENT_ID, idsm::Severity::Major, idsm::EventSource::Can, false));
    EXPECT_FALSE(idsm.isEventAllowed(EVENT_ID, 0U));
}

TEST(IdsmReportingTest, QueueOverflowDropsAndCounts)
{
    idsm::Idsm idsm;
    ASSERT_TRUE(idsm.defineEvent(EVENT_ID, idsm::Severity::Major, idsm::EventSource::Can));

    uint32_t const maxPending = static_cast<uint32_t>(idsm::MAX_PENDING);
    for (uint32_t i = 0U; i < maxPending; ++i)
    {
        EXPECT_TRUE(idsm.report(makeEvent(EVENT_ID, i)));
    }
    EXPECT_EQ(idsm.getPendingCount(), idsm::MAX_PENDING);

    EXPECT_FALSE(idsm.report(makeEvent(EVENT_ID, maxPending)));
    EXPECT_EQ(idsm.getPendingCount(), idsm::MAX_PENDING);
    EXPECT_EQ(idsm.getCounter(EVENT_ID).dropped, 1U);
    EXPECT_EQ(idsm.getDroppedReportCount(), 1U);
}

TEST(IdsmReportingTest, MainFunctionDrainsQueueThroughSink)
{
    idsm::Idsm idsm;
    ASSERT_TRUE(idsm.defineEvent(EVENT_ID, idsm::Severity::Major, idsm::EventSource::Can));

    ReportCollector collector;
    idsm.setSink(idsm::Idsm::ReportSink(collector));

    ASSERT_TRUE(idsm.report(makeEvent(EVENT_ID, 10U)));
    ASSERT_TRUE(idsm.report(makeEvent(EVENT_ID, 20U)));
    EXPECT_EQ(idsm.getPendingCount(), 2U);
    EXPECT_TRUE(collector.events.empty());

    idsm.mainFunction(30U);
    EXPECT_EQ(idsm.getPendingCount(), 0U);
    ASSERT_EQ(collector.events.size(), 2U);
    EXPECT_EQ(collector.events[0U].timestampMs, 10U);
    EXPECT_EQ(collector.events[1U].timestampMs, 20U);
}

TEST(IdsmReportingTest, MainFunctionWithoutSinkKeepsReportsQueued)
{
    idsm::Idsm idsm;
    ASSERT_TRUE(idsm.defineEvent(EVENT_ID, idsm::Severity::Major, idsm::EventSource::Can));
    ASSERT_TRUE(idsm.report(makeEvent(EVENT_ID, 0U)));

    idsm.mainFunction(100U);
    EXPECT_EQ(idsm.getPendingCount(), 1U);
}

TEST(IdsmReportingTest, ContextIsForwardedToSink)
{
    idsm::Idsm idsm;
    ASSERT_TRUE(idsm.defineEvent(EVENT_ID, idsm::Severity::Major, idsm::EventSource::Diag));

    ReportCollector collector;
    idsm.setSink(idsm::Idsm::ReportSink(collector));

    idsm::SecurityEvent event = makeEvent(EVENT_ID, 5U);
    event.context             = "diagnostic_session";
    ASSERT_TRUE(idsm.report(event));

    idsm.mainFunction(5U);
    ASSERT_EQ(collector.events.size(), 1U);
    EXPECT_STREQ(collector.events[0U].context.c_str(), "diagnostic_session");
}
