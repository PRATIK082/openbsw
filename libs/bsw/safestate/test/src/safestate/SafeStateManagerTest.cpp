/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include "safestate/SafeStateManager.h"

#include <modearbiter/ModeArbiter.h>

#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <vector>

namespace
{
using EcuMode = ::modearbiter::EcuMode;
using Arbiter = ::modearbiter::ModeArbiter;
using Manager = ::safestate::SafeStateManager;

class SafeStateManagerTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        Arbiter::getInstance().clear();
        Manager::getInstance().clear();
    }

    void TearDown() override
    {
        Manager::getInstance().clear();
        Arbiter::getInstance().clear();
    }

    static Manager& manager() { return Manager::getInstance(); }

    static Arbiter& arbiter() { return Arbiter::getInstance(); }

    /// Request \p mode and let the arbiter apply it.
    static void applyMode(EcuMode const mode)
    {
        arbiter().requestMode(mode);
        arbiter().mainFunction(1U);
    }
};

TEST_F(SafeStateManagerTest, InitiallyInactive)
{
    EXPECT_FALSE(manager().isSafeStateActive());
    EXPECT_EQ(std::string(), manager().getSafeStateReason());
    EXPECT_EQ(0U, manager().getEntryCount());
    EXPECT_EQ(0U, manager().getExitCount());
    EXPECT_FALSE(manager().exitSafeState());
}

TEST_F(SafeStateManagerTest, EnterRequestsSafeModeAndRunsActions)
{
    applyMode(EcuMode::NORMAL);

    uint32_t firstRuns  = 0U;
    uint32_t secondRuns = 0U;
    manager().registerSafeStateAction("FIRST", [&firstRuns]() { ++firstRuns; });
    manager().registerSafeStateAction("SECOND", [&secondRuns]() { ++secondRuns; });
    manager().setReasonActions("overvoltage", {"FIRST", "SECOND"});

    EXPECT_TRUE(manager().enterSafeState("overvoltage"));
    EXPECT_TRUE(manager().isSafeStateActive());
    EXPECT_EQ("overvoltage", manager().getSafeStateReason());
    EXPECT_EQ(1U, manager().getEntryCount());
    EXPECT_EQ(1U, firstRuns);
    EXPECT_EQ(1U, secondRuns);

    // The mode request is latched until the ModeArbiter is ticked.
    EXPECT_EQ(EcuMode::NORMAL, arbiter().getCurrentMode());
    arbiter().mainFunction(2U);
    EXPECT_EQ(Manager::SAFE_ECU_MODE, arbiter().getCurrentMode());
}

TEST_F(SafeStateManagerTest, RepeatedEnterIsIdempotent)
{
    uint32_t runs = 0U;
    manager().registerSafeStateAction("ACTION", [&runs]() { ++runs; });
    manager().setReasonActions("reason", {"ACTION"});
    manager().setReasonActions("other", {"ACTION"});

    EXPECT_TRUE(manager().enterSafeState("reason"));
    EXPECT_FALSE(manager().enterSafeState("reason"));
    EXPECT_FALSE(manager().enterSafeState("other"));

    EXPECT_EQ(1U, runs);
    EXPECT_EQ(1U, manager().getEntryCount());
    EXPECT_EQ("reason", manager().getSafeStateReason());
}

TEST_F(SafeStateManagerTest, EmptyReasonIsRejected)
{
    EXPECT_FALSE(manager().enterSafeState(""));
    EXPECT_FALSE(manager().isSafeStateActive());
    EXPECT_EQ(0U, manager().getEntryCount());
}

TEST_F(SafeStateManagerTest, UnknownReasonEntersWithoutActions)
{
    // Safety must not depend on configuration: an unregistered reason still
    // enters the safe state, it just runs no actions.
    EXPECT_TRUE(manager().enterSafeState("unregistered"));
    EXPECT_TRUE(manager().isSafeStateActive());
    EXPECT_EQ("unregistered", manager().getSafeStateReason());
    EXPECT_EQ(1U, manager().getEntryCount());
}

TEST_F(SafeStateManagerTest, UnknownActionNameIsIgnored)
{
    uint32_t runs = 0U;
    manager().registerSafeStateAction("KNOWN", [&runs]() { ++runs; });
    manager().setReasonActions("reason", {"KNOWN", "MISSING"});

    EXPECT_TRUE(manager().enterSafeState("reason"));
    EXPECT_EQ(1U, runs);
}

TEST_F(SafeStateManagerTest, ExitIsRefusedWithoutRecoveryCondition)
{
    applyMode(EcuMode::NORMAL);
    EXPECT_TRUE(manager().enterSafeState("reason"));
    arbiter().mainFunction(1U);
    ASSERT_EQ(Manager::SAFE_ECU_MODE, arbiter().getCurrentMode());

    EXPECT_FALSE(manager().exitSafeState());
    EXPECT_TRUE(manager().isSafeStateActive());
    EXPECT_EQ(0U, manager().getExitCount());

    arbiter().mainFunction(2U);
    EXPECT_EQ(Manager::SAFE_ECU_MODE, arbiter().getCurrentMode());
}

TEST_F(SafeStateManagerTest, ExitIsRefusedWhileRecoveryConditionIsFalse)
{
    bool recoverable = false;
    manager().setRecoveryCondition("reason", [&recoverable]() { return recoverable; });
    EXPECT_TRUE(manager().enterSafeState("reason"));

    EXPECT_FALSE(manager().exitSafeState());
    EXPECT_TRUE(manager().isSafeStateActive());

    recoverable = true;
    EXPECT_TRUE(manager().exitSafeState());
    EXPECT_FALSE(manager().isSafeStateActive());
}

TEST_F(SafeStateManagerTest, ExitReturnsToNormalWhenRecoveryAllows)
{
    applyMode(EcuMode::NORMAL);
    EXPECT_TRUE(manager().enterSafeState("reason"));
    arbiter().mainFunction(1U);
    ASSERT_EQ(Manager::SAFE_ECU_MODE, arbiter().getCurrentMode());

    manager().setRecoveryCondition("reason", []() { return true; });
    EXPECT_TRUE(manager().exitSafeState());
    EXPECT_FALSE(manager().isSafeStateActive());
    EXPECT_EQ(std::string(), manager().getSafeStateReason());
    EXPECT_EQ(1U, manager().getExitCount());

    arbiter().mainFunction(2U);
    EXPECT_EQ(Manager::NORMAL_ECU_MODE, arbiter().getCurrentMode());
}

TEST_F(SafeStateManagerTest, DefaultRecoveryConditionApplies)
{
    manager().setDefaultRecoveryCondition([]() { return true; });
    EXPECT_TRUE(manager().enterSafeState("reason"));
    EXPECT_TRUE(manager().exitSafeState());
    EXPECT_EQ(1U, manager().getExitCount());
}

TEST_F(SafeStateManagerTest, PerReasonRecoveryConditionOverridesDefault)
{
    manager().setDefaultRecoveryCondition([]() { return true; });
    manager().setRecoveryCondition("reason", []() { return false; });
    EXPECT_TRUE(manager().enterSafeState("reason"));
    EXPECT_FALSE(manager().exitSafeState());
    EXPECT_TRUE(manager().isSafeStateActive());
}

TEST_F(SafeStateManagerTest, CountersTrackEntriesAndExits)
{
    manager().setDefaultRecoveryCondition([]() { return true; });

    EXPECT_TRUE(manager().enterSafeState("first"));
    EXPECT_TRUE(manager().exitSafeState());
    EXPECT_TRUE(manager().enterSafeState("second"));
    EXPECT_TRUE(manager().exitSafeState());

    EXPECT_EQ(2U, manager().getEntryCount());
    EXPECT_EQ(2U, manager().getExitCount());
}

TEST_F(SafeStateManagerTest, MainFunctionLeavesOnFirstTickWithoutConfirmationTime)
{
    manager().setRecoveryCondition("reason", []() { return true; });
    EXPECT_TRUE(manager().enterSafeState("reason"));

    manager().mainFunction(5U);
    EXPECT_FALSE(manager().isSafeStateActive());
    EXPECT_EQ(1U, manager().getExitCount());
}

TEST_F(SafeStateManagerTest, MainFunctionWaitsForRecoveryConfirmation)
{
    manager().setRecoveryConfirmationTime(100U);
    bool recoverable = false;
    manager().setRecoveryCondition("reason", [&recoverable]() { return recoverable; });
    EXPECT_TRUE(manager().enterSafeState("reason"));

    manager().mainFunction(1000U);
    EXPECT_TRUE(manager().isSafeStateActive());

    recoverable = true;
    manager().mainFunction(1000U); // starts the confirmation window
    EXPECT_TRUE(manager().isSafeStateActive());
    manager().mainFunction(1050U);
    EXPECT_TRUE(manager().isSafeStateActive());
    manager().mainFunction(1100U); // 100 ms elapsed
    EXPECT_FALSE(manager().isSafeStateActive());
    EXPECT_EQ(1U, manager().getExitCount());
}

TEST_F(SafeStateManagerTest, MainFunctionReassertsSafeModeWhileLatched)
{
    applyMode(EcuMode::NORMAL);
    EXPECT_TRUE(manager().enterSafeState("reason"));
    arbiter().mainFunction(1U);
    ASSERT_EQ(Manager::SAFE_ECU_MODE, arbiter().getCurrentMode());

    // Someone else forces NORMAL while recovery is not allowed.
    applyMode(EcuMode::NORMAL);
    ASSERT_EQ(EcuMode::NORMAL, arbiter().getCurrentMode());

    manager().mainFunction(10U);
    arbiter().mainFunction(11U);
    EXPECT_EQ(Manager::SAFE_ECU_MODE, arbiter().getCurrentMode());
    EXPECT_TRUE(manager().isSafeStateActive());
}

TEST_F(SafeStateManagerTest, ModeArbiterActionsDriveSafeState)
{
    manager().registerModeArbiterActions();
    arbiter().setModeActions(Manager::SAFE_ECU_MODE, {std::string(Manager::MODE_ACTION_ENTER)});
    arbiter().setModeActions(Manager::NORMAL_ECU_MODE, {std::string(Manager::MODE_ACTION_EXIT)});

    arbiter().requestMode(Manager::SAFE_ECU_MODE);
    arbiter().mainFunction(1U);
    EXPECT_TRUE(manager().isSafeStateActive());
    EXPECT_EQ(std::string(Manager::MODE_ACTION_ENTER), manager().getSafeStateReason());

    manager().setRecoveryCondition(Manager::MODE_ACTION_ENTER, []() { return true; });
    arbiter().requestMode(Manager::NORMAL_ECU_MODE);
    arbiter().mainFunction(2U);
    EXPECT_FALSE(manager().isSafeStateActive());
    EXPECT_EQ(1U, manager().getExitCount());
}

TEST_F(SafeStateManagerTest, ActionRegistrationCanBeReplacedAndRemoved)
{
    uint32_t first  = 0U;
    uint32_t second = 0U;
    manager().registerSafeStateAction("ACTION", [&first]() { ++first; });
    EXPECT_TRUE(manager().hasSafeStateAction("ACTION"));
    manager().registerSafeStateAction("ACTION", [&second]() { ++second; });
    manager().setReasonActions("reason", {"ACTION"});

    EXPECT_TRUE(manager().enterSafeState("reason"));
    EXPECT_EQ(0U, first);
    EXPECT_EQ(1U, second);

    EXPECT_TRUE(manager().unregisterSafeStateAction("ACTION"));
    EXPECT_FALSE(manager().hasSafeStateAction("ACTION"));
    EXPECT_FALSE(manager().unregisterSafeStateAction("ACTION"));
}

} // namespace
