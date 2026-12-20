/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <multicore/CoreManager.h>

#include <cstdint>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

namespace
{

using ::testing::Return;

class MockCoreLauncher : public multicore::ICoreLauncher
{
public:
    MOCK_METHOD(bool, start, (multicore::CoreId core), (override));
    MOCK_METHOD(bool, requestStop, (multicore::CoreId core), (override));
};

} // namespace

TEST(CoreManagerTest, RegistrationValidation)
{
    multicore::CoreManager manager;

    EXPECT_FALSE(manager.registerCore(multicore::CoreManager::INVALID_CORE_ID, "invalid"));
    EXPECT_FALSE(manager.registerCore(0U, nullptr));

    EXPECT_TRUE(manager.registerCore(0U, "core0"));
    EXPECT_FALSE(manager.registerCore(0U, "duplicate"));
    EXPECT_FALSE(manager.registerCore(1U, "this-name-is-far-too-long"));

    EXPECT_TRUE(manager.isRegistered(0U));
    EXPECT_FALSE(manager.isRegistered(1U));
    EXPECT_STREQ(manager.getName(0U), "core0");
    EXPECT_STREQ(manager.getName(1U), "");
    EXPECT_EQ(manager.getRegisteredCoreCount(), 1U);
}

TEST(CoreManagerTest, RegistrationIsBounded)
{
    multicore::CoreManager manager;

    for (std::uint8_t i = 0U; i < multicore::CoreManager::MAX_CORES; ++i)
    {
        EXPECT_TRUE(manager.registerCore(static_cast<multicore::CoreId>(i * 2U), "core"));
    }
    EXPECT_EQ(manager.getRegisteredCoreCount(), multicore::CoreManager::MAX_CORES);
    EXPECT_FALSE(manager.registerCore(static_cast<multicore::CoreId>(100U), "overflow"));
}

TEST(CoreManagerTest, UnknownCoreAccessIsRejected)
{
    multicore::CoreManager manager;

    EXPECT_FALSE(manager.startCore(7U));
    EXPECT_FALSE(manager.notifyBooted(7U));
    EXPECT_FALSE(manager.requestStop(7U));
    EXPECT_FALSE(manager.notifyAlive(7U));
    EXPECT_FALSE(manager.setState(7U, multicore::CoreState::Running));
    EXPECT_EQ(manager.getState(7U), multicore::CoreState::Offline);
    EXPECT_FALSE(manager.isRunning(7U));
    EXPECT_EQ(manager.getHeartbeatCount(7U), 0U);
    EXPECT_EQ(manager.getStartRequestCount(7U), 0U);
    EXPECT_EQ(manager.getStopRequestCount(7U), 0U);
    EXPECT_EQ(manager.getFailureCount(7U), 0U);
}

TEST(CoreManagerTest, StateTransitions)
{
    multicore::CoreManager manager;
    ASSERT_TRUE(manager.registerCore(0U, "core0"));

    EXPECT_EQ(manager.getState(0U), multicore::CoreState::Offline);
    EXPECT_FALSE(manager.isRunning(0U));
    EXPECT_FALSE(manager.notifyBooted(0U));

    EXPECT_TRUE(manager.startCore(0U));
    EXPECT_EQ(manager.getState(0U), multicore::CoreState::Booting);
    EXPECT_FALSE(manager.startCore(0U));

    EXPECT_TRUE(manager.notifyBooted(0U));
    EXPECT_EQ(manager.getState(0U), multicore::CoreState::Running);
    EXPECT_TRUE(manager.isRunning(0U));
    EXPECT_FALSE(manager.notifyBooted(0U));

    EXPECT_TRUE(manager.requestStop(0U));
    manager.mainFunction(0U);
    EXPECT_EQ(manager.getState(0U), multicore::CoreState::Halted);
    EXPECT_FALSE(manager.requestStop(0U));

    EXPECT_TRUE(manager.setState(0U, multicore::CoreState::Offline));
    EXPECT_EQ(manager.getState(0U), multicore::CoreState::Offline);
    EXPECT_TRUE(manager.startCore(0U));
}

TEST(CoreManagerTest, LauncherStartAndStop)
{
    MockCoreLauncher launcher;
    multicore::CoreManager manager(&launcher);
    ASSERT_TRUE(manager.registerCore(3U, "core3"));

    EXPECT_CALL(launcher, start(static_cast<multicore::CoreId>(3U))).WillOnce(Return(true));
    EXPECT_TRUE(manager.startCore(3U));
    manager.mainFunction(1U);
    EXPECT_EQ(manager.getState(3U), multicore::CoreState::Booting);
    EXPECT_TRUE(manager.notifyBooted(3U));

    EXPECT_CALL(launcher, requestStop(static_cast<multicore::CoreId>(3U))).WillOnce(Return(true));
    EXPECT_TRUE(manager.requestStop(3U));
    manager.mainFunction(2U);
    EXPECT_EQ(manager.getState(3U), multicore::CoreState::Halted);
}

TEST(CoreManagerTest, LauncherStartFailureMarksCoreFailed)
{
    MockCoreLauncher launcher;
    multicore::CoreManager manager(&launcher);
    ASSERT_TRUE(manager.registerCore(4U, "core4"));

    EXPECT_CALL(launcher, start(static_cast<multicore::CoreId>(4U))).WillOnce(Return(false));
    EXPECT_TRUE(manager.startCore(4U));
    manager.mainFunction(1U);

    EXPECT_EQ(manager.getState(4U), multicore::CoreState::Failed);
    EXPECT_EQ(manager.getFailureCount(4U), 1U);
}

TEST(CoreManagerTest, HeartbeatTimeoutMarksCoreFailed)
{
    multicore::CoreManager manager(nullptr, 100U);
    ASSERT_TRUE(manager.registerCore(0U, "core0"));
    ASSERT_TRUE(manager.startCore(0U));
    ASSERT_TRUE(manager.notifyBooted(0U));

    manager.mainFunction(0U);
    ASSERT_TRUE(manager.notifyAlive(0U));
    EXPECT_EQ(manager.getHeartbeatCount(0U), 1U);

    manager.mainFunction(100U);
    EXPECT_TRUE(manager.isRunning(0U));

    manager.mainFunction(101U);
    EXPECT_EQ(manager.getState(0U), multicore::CoreState::Failed);
    EXPECT_EQ(manager.getFailureCount(0U), 1U);

    // A late heartbeat does not revive a failed core.
    EXPECT_TRUE(manager.notifyAlive(0U));
    manager.mainFunction(150U);
    EXPECT_EQ(manager.getState(0U), multicore::CoreState::Failed);
}

TEST(CoreManagerTest, HeartbeatTimeoutHandlesTimeWrapAround)
{
    multicore::CoreManager manager(nullptr, 100U);
    ASSERT_TRUE(manager.registerCore(0U, "core0"));
    ASSERT_TRUE(manager.startCore(0U));
    ASSERT_TRUE(manager.notifyBooted(0U));

    manager.mainFunction(0xFFFFFFF0U);
    ASSERT_TRUE(manager.notifyAlive(0U));

    manager.mainFunction(0x20U); // 0x30 ms later, wraps around
    EXPECT_TRUE(manager.isRunning(0U));

    manager.mainFunction(0x60U); // 0x70 ms later, wraps around
    EXPECT_EQ(manager.getState(0U), multicore::CoreState::Failed);
}

TEST(CoreManagerTest, HeartbeatTimeoutIsConfigurable)
{
    multicore::CoreManager manager(nullptr, 100U);
    EXPECT_EQ(manager.getHeartbeatTimeoutMs(), 100U);

    manager.setHeartbeatTimeoutMs(500U);
    EXPECT_EQ(manager.getHeartbeatTimeoutMs(), 500U);
}

TEST(CoreManagerTest, PerCoreCounters)
{
    multicore::CoreManager manager;
    ASSERT_TRUE(manager.registerCore(1U, "core1"));

    EXPECT_TRUE(manager.startCore(1U));
    EXPECT_FALSE(manager.startCore(1U)); // rejected, not counted
    EXPECT_TRUE(manager.notifyBooted(1U));
    EXPECT_TRUE(manager.notifyAlive(1U));
    EXPECT_TRUE(manager.notifyAlive(1U));
    EXPECT_TRUE(manager.requestStop(1U));
    manager.mainFunction(0U);

    EXPECT_EQ(manager.getStartRequestCount(1U), 1U);
    EXPECT_EQ(manager.getStopRequestCount(1U), 1U);
    EXPECT_EQ(manager.getHeartbeatCount(1U), 2U);
    EXPECT_EQ(manager.getFailureCount(1U), 0U);

    EXPECT_TRUE(manager.startCore(1U)); // restart from Halted
    EXPECT_TRUE(manager.setState(1U, multicore::CoreState::Failed));
    EXPECT_EQ(manager.getFailureCount(1U), 1U);

    EXPECT_TRUE(manager.setState(1U, multicore::CoreState::Failed));
    EXPECT_EQ(manager.getFailureCount(1U), 1U); // no double count
}

TEST(CoreManagerTest, AggregateEcuState)
{
    multicore::CoreManager manager;
    EXPECT_EQ(manager.getEcuState(), multicore::EcuState::Offline);

    ASSERT_TRUE(manager.registerCore(0U, "core0"));
    ASSERT_TRUE(manager.registerCore(1U, "core1"));
    EXPECT_EQ(manager.getEcuState(), multicore::EcuState::Offline);

    EXPECT_TRUE(manager.startCore(0U));
    EXPECT_EQ(manager.getEcuState(), multicore::EcuState::Startup);

    EXPECT_TRUE(manager.notifyBooted(0U));
    EXPECT_EQ(manager.getEcuState(), multicore::EcuState::Mixed);

    EXPECT_TRUE(manager.startCore(1U));
    EXPECT_TRUE(manager.notifyBooted(1U));
    EXPECT_EQ(manager.getEcuState(), multicore::EcuState::Running);

    EXPECT_TRUE(manager.setState(0U, multicore::CoreState::Failed));
    EXPECT_EQ(manager.getEcuState(), multicore::EcuState::Failed);

    multicore::CoreManager halted;
    ASSERT_TRUE(halted.registerCore(0U, "core0"));
    ASSERT_TRUE(halted.registerCore(1U, "core1"));
    EXPECT_TRUE(halted.setState(0U, multicore::CoreState::Halted));
    EXPECT_TRUE(halted.setState(1U, multicore::CoreState::Halted));
    EXPECT_EQ(halted.getEcuState(), multicore::EcuState::Shutdown);
}

TEST(CoreManagerTest, StateCountsAndActiveCores)
{
    multicore::CoreManager manager;
    ASSERT_TRUE(manager.registerCore(0U, "core0"));
    ASSERT_TRUE(manager.registerCore(1U, "core1"));
    ASSERT_TRUE(manager.registerCore(2U, "core2"));

    EXPECT_EQ(manager.getActiveCoreCount(), 0U);

    EXPECT_TRUE(manager.startCore(0U));
    EXPECT_TRUE(manager.startCore(1U));
    EXPECT_TRUE(manager.notifyBooted(0U));

    EXPECT_EQ(manager.countByState(multicore::CoreState::Booting), 1U);
    EXPECT_EQ(manager.countByState(multicore::CoreState::Running), 1U);
    EXPECT_EQ(manager.countByState(multicore::CoreState::Offline), 1U);
    EXPECT_EQ(manager.getActiveCoreCount(), 2U);

    manager.mainFunction(0U);
    EXPECT_EQ(manager.getState(2U), multicore::CoreState::Offline);
}
