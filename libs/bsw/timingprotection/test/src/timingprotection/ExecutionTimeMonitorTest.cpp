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

#include <gtest/gtest.h>

namespace
{

using timingprotection::ExecutionTimeMonitor;
using timingprotection::ViolationCallback;
using timingprotection::ViolationType;

struct ViolationRecorder
{
    uint32_t calls{0U};
    uint16_t lastId{0U};
    ViolationType lastType{ViolationType::TooFast};

    void onViolation(uint16_t id, ViolationType type)
    {
        ++calls;
        lastId   = id;
        lastType = type;
    }
};

class ExecutionTimeMonitorTest : public ::testing::Test
{
protected:
    ExecutionTimeMonitor monitor;
};

TEST_F(ExecutionTimeMonitorTest, WithinWindowIsAccepted)
{
    ASSERT_TRUE(monitor.registerEntity(1U, "task1", 10U, 100U));
    EXPECT_TRUE(monitor.isRegistered(1U));
    ASSERT_TRUE(monitor.start(1U, 1000U));
    EXPECT_TRUE(monitor.isRunning(1U));
    ASSERT_TRUE(monitor.stop(1U, 1050U));
    EXPECT_FALSE(monitor.isRunning(1U));
    EXPECT_FALSE(monitor.isViolated(1U));
    EXPECT_EQ(0U, monitor.getViolationCount(1U));
    EXPECT_EQ(50U, monitor.getLastElapsedMs(1U));
}

TEST_F(ExecutionTimeMonitorTest, DeadlineExceededOnStop)
{
    ASSERT_TRUE(monitor.registerEntity(2U, "task2", 0U, 100U));
    ASSERT_TRUE(monitor.start(2U, 500U));
    ASSERT_TRUE(monitor.stop(2U, 650U));
    EXPECT_TRUE(monitor.isViolated(2U));
    EXPECT_EQ(1U, monitor.getViolationCount(2U));
    EXPECT_EQ(150U, monitor.getLastElapsedMs(2U));
}

TEST_F(ExecutionTimeMonitorTest, TooFastOnStop)
{
    ASSERT_TRUE(monitor.registerEntity(3U, "task3", 20U, 100U));
    ASSERT_TRUE(monitor.start(3U, 700U));
    ASSERT_TRUE(monitor.stop(3U, 710U));
    EXPECT_TRUE(monitor.isViolated(3U));
    EXPECT_EQ(1U, monitor.getViolationCount(3U));
    EXPECT_EQ(10U, monitor.getLastElapsedMs(3U));
}

TEST_F(ExecutionTimeMonitorTest, ZeroMaximumDisablesDeadlineCheck)
{
    ASSERT_TRUE(monitor.registerEntity(4U, "task4", 10U, 0U));
    ASSERT_TRUE(monitor.start(4U, 0U));
    ASSERT_TRUE(monitor.stop(4U, 1000U));
    EXPECT_FALSE(monitor.isViolated(4U));
    EXPECT_EQ(0U, monitor.getViolationCount(4U));

    ASSERT_TRUE(monitor.start(4U, 2000U));
    ASSERT_TRUE(monitor.stop(4U, 2005U));
    EXPECT_TRUE(monitor.isViolated(4U));
    EXPECT_EQ(1U, monitor.getViolationCount(4U));
}

TEST_F(ExecutionTimeMonitorTest, RunningEntityDeadlineReportedOnceByMainFunction)
{
    ASSERT_TRUE(monitor.registerEntity(5U, "task5", 0U, 100U));
    ASSERT_TRUE(monitor.start(5U, 1000U));

    monitor.mainFunction(1050U);
    EXPECT_FALSE(monitor.isViolated(5U));
    EXPECT_EQ(0U, monitor.getViolationCount(5U));
    EXPECT_EQ(50U, monitor.getLastElapsedMs(5U));

    monitor.mainFunction(1101U);
    EXPECT_TRUE(monitor.isViolated(5U));
    EXPECT_EQ(1U, monitor.getViolationCount(5U));
    EXPECT_TRUE(monitor.isRunning(5U));

    monitor.mainFunction(1200U);
    EXPECT_EQ(1U, monitor.getViolationCount(5U));

    ASSERT_TRUE(monitor.stop(5U, 1210U));
    EXPECT_EQ(1U, monitor.getViolationCount(5U));
    EXPECT_EQ(210U, monitor.getLastElapsedMs(5U));
    EXPECT_FALSE(monitor.isRunning(5U));
}

TEST_F(ExecutionTimeMonitorTest, CallbackInvokedOncePerViolation)
{
    ViolationRecorder recorder;
    monitor.setViolationCallback(
        ViolationCallback::create<ViolationRecorder, &ViolationRecorder::onViolation>(recorder));

    ASSERT_TRUE(monitor.registerEntity(6U, "task6", 10U, 100U));

    ASSERT_TRUE(monitor.start(6U, 0U));
    ASSERT_TRUE(monitor.stop(6U, 5U));
    EXPECT_EQ(1U, recorder.calls);
    EXPECT_EQ(6U, recorder.lastId);
    EXPECT_EQ(ViolationType::TooFast, recorder.lastType);

    ASSERT_TRUE(monitor.start(6U, 100U));
    ASSERT_TRUE(monitor.stop(6U, 250U));
    EXPECT_EQ(2U, recorder.calls);
    EXPECT_EQ(ViolationType::DeadlineExceeded, recorder.lastType);

    ASSERT_TRUE(monitor.start(6U, 300U));
    monitor.mainFunction(401U);
    monitor.mainFunction(450U);
    EXPECT_EQ(3U, recorder.calls);
    ASSERT_TRUE(monitor.stop(6U, 450U));

    ASSERT_TRUE(monitor.start(6U, 500U));
    ASSERT_TRUE(monitor.stop(6U, 550U));
    EXPECT_EQ(3U, recorder.calls);
}

TEST_F(ExecutionTimeMonitorTest, UnregisteredIdIsRejected)
{
    EXPECT_FALSE(monitor.start(42U, 0U));
    EXPECT_FALSE(monitor.stop(42U, 10U));
    EXPECT_FALSE(monitor.unregisterEntity(42U));
    EXPECT_FALSE(monitor.isRegistered(42U));
    EXPECT_FALSE(monitor.isRunning(42U));
    EXPECT_FALSE(monitor.isViolated(42U));
    EXPECT_EQ(0U, monitor.getViolationCount(42U));
    EXPECT_EQ(0U, monitor.getLastElapsedMs(42U));
    EXPECT_STREQ("", monitor.getName(42U));
}

TEST_F(ExecutionTimeMonitorTest, DuplicateRegistrationIsRejected)
{
    ASSERT_TRUE(monitor.registerEntity(7U, "task7", 0U, 50U));
    EXPECT_FALSE(monitor.registerEntity(7U, "task7-again", 0U, 50U));
    EXPECT_EQ(1U, monitor.getEntityCount());
    EXPECT_STREQ("task7", monitor.getName(7U));
}

TEST_F(ExecutionTimeMonitorTest, InvalidWindowIsRejected)
{
    EXPECT_FALSE(monitor.registerEntity(8U, "task8", 100U, 50U));
    EXPECT_FALSE(monitor.isRegistered(8U));
    EXPECT_EQ(0U, monitor.getEntityCount());
}

TEST_F(ExecutionTimeMonitorTest, StopWithoutStartIsRejected)
{
    ASSERT_TRUE(monitor.registerEntity(9U, "task9", 0U, 100U));
    EXPECT_FALSE(monitor.stop(9U, 10U));

    ASSERT_TRUE(monitor.start(9U, 0U));
    EXPECT_FALSE(monitor.start(9U, 5U));
    EXPECT_EQ(0U, monitor.getViolationCount(9U));

    ASSERT_TRUE(monitor.stop(9U, 20U));
    EXPECT_FALSE(monitor.stop(9U, 30U));
}

TEST_F(ExecutionTimeMonitorTest, CountersAccumulateAcrossMeasurements)
{
    ASSERT_TRUE(monitor.registerEntity(10U, "task10", 5U, 10U));

    ASSERT_TRUE(monitor.start(10U, 0U));
    ASSERT_TRUE(monitor.stop(10U, 2U));
    EXPECT_EQ(1U, monitor.getViolationCount(10U));
    EXPECT_EQ(2U, monitor.getLastElapsedMs(10U));

    ASSERT_TRUE(monitor.start(10U, 100U));
    ASSERT_TRUE(monitor.stop(10U, 200U));
    EXPECT_EQ(2U, monitor.getViolationCount(10U));
    EXPECT_EQ(100U, monitor.getLastElapsedMs(10U));

    ASSERT_TRUE(monitor.start(10U, 300U));
    ASSERT_TRUE(monitor.stop(10U, 307U));
    EXPECT_EQ(2U, monitor.getViolationCount(10U));
    EXPECT_EQ(7U, monitor.getLastElapsedMs(10U));
}

TEST_F(ExecutionTimeMonitorTest, UnregisterClearsState)
{
    ASSERT_TRUE(monitor.registerEntity(11U, "task11", 0U, 10U));
    ASSERT_TRUE(monitor.start(11U, 0U));
    ASSERT_TRUE(monitor.stop(11U, 50U));
    ASSERT_TRUE(monitor.isViolated(11U));

    ASSERT_TRUE(monitor.unregisterEntity(11U));
    EXPECT_FALSE(monitor.isRegistered(11U));
    EXPECT_FALSE(monitor.isRunning(11U));
    EXPECT_FALSE(monitor.isViolated(11U));
    EXPECT_EQ(0U, monitor.getViolationCount(11U));
    EXPECT_EQ(0U, monitor.getLastElapsedMs(11U));
    EXPECT_EQ(0U, monitor.getEntityCount());

    ASSERT_TRUE(monitor.registerEntity(11U, "task11", 0U, 10U));
    EXPECT_EQ(0U, monitor.getViolationCount(11U));
    EXPECT_FALSE(monitor.isViolated(11U));
}

TEST_F(ExecutionTimeMonitorTest, CapacityOverflowIsRejected)
{
    for (uint16_t id = 0U; id < timingprotection::MAX_ENTITIES; ++id)
    {
        ASSERT_TRUE(monitor.registerEntity(id, "entity", 0U, 10U));
    }
    EXPECT_EQ(timingprotection::MAX_ENTITIES, monitor.getEntityCount());
    EXPECT_FALSE(monitor.registerEntity(timingprotection::MAX_ENTITIES, "overflow", 0U, 10U));

    ASSERT_TRUE(monitor.unregisterEntity(5U));
    EXPECT_TRUE(monitor.registerEntity(timingprotection::MAX_ENTITIES, "reused", 0U, 10U));
    EXPECT_EQ(timingprotection::MAX_ENTITIES, monitor.getEntityCount());
}

TEST_F(ExecutionTimeMonitorTest, MillisecondWrapAroundIsHandled)
{
    ASSERT_TRUE(monitor.registerEntity(12U, "shortWrap", 0U, 100U));
    ASSERT_TRUE(monitor.start(12U, 0xFFFFFFF0U));
    ASSERT_TRUE(monitor.stop(12U, 0x00000010U));
    EXPECT_EQ(32U, monitor.getLastElapsedMs(12U));
    EXPECT_FALSE(monitor.isViolated(12U));

    ASSERT_TRUE(monitor.registerEntity(13U, "longWrap", 0U, 100U));
    ASSERT_TRUE(monitor.start(13U, 0xFFFFFF00U));
    ASSERT_TRUE(monitor.stop(13U, 0x00000100U));
    EXPECT_EQ(512U, monitor.getLastElapsedMs(13U));
    EXPECT_TRUE(monitor.isViolated(13U));
    EXPECT_EQ(1U, monitor.getViolationCount(13U));
}

TEST_F(ExecutionTimeMonitorTest, RestartResetsViolationFlagButNotCounter)
{
    ASSERT_TRUE(monitor.registerEntity(14U, "task14", 0U, 10U));
    ASSERT_TRUE(monitor.start(14U, 0U));
    ASSERT_TRUE(monitor.stop(14U, 20U));
    ASSERT_TRUE(monitor.isViolated(14U));

    ASSERT_TRUE(monitor.start(14U, 30U));
    EXPECT_FALSE(monitor.isViolated(14U));
    ASSERT_TRUE(monitor.stop(14U, 35U));
    EXPECT_FALSE(monitor.isViolated(14U));
    EXPECT_EQ(1U, monitor.getViolationCount(14U));
}

TEST_F(ExecutionTimeMonitorTest, EntityNameIsStoredAndTruncated)
{
    char const* longName = "abcdefghijklmnopqrstuvwxyz0123456789";
    ASSERT_TRUE(monitor.registerEntity(15U, longName, 0U, 10U));
    EXPECT_STREQ("abcdefghijklmnopqrstuvwxyz012345", monitor.getName(15U));
}

} // namespace
