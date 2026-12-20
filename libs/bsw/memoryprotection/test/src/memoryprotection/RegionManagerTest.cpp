/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <memoryprotection/RegionManager.h>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

namespace
{

using memoryprotection::AccessResult;
using memoryprotection::AccessType;
using memoryprotection::IMemoryProtectionUnit;
using memoryprotection::MAX_REGIONS;
using memoryprotection::RegionConfig;
using memoryprotection::RegionId;
using memoryprotection::RegionManager;
using memoryprotection::RegionResult;
using memoryprotection::ViolationCallback;

using ::testing::AllOf;
using ::testing::Eq;
using ::testing::Field;
using ::testing::Return;

class MockMemoryProtectionUnit : public IMemoryProtectionUnit
{
public:
    MOCK_METHOD(bool, configureRegion, (RegionConfig const& config), (override));
    MOCK_METHOD(bool, disableRegion, (RegionId id), (override));
    MOCK_METHOD(bool, enable, (bool enabled), (override));
};

RegionConfig makeRegion(
    RegionId id,
    uint32_t baseAddress,
    uint32_t size,
    bool readAccess    = true,
    bool writeAccess   = false,
    bool executeAccess = false,
    bool enabled       = true)
{
    RegionConfig config;
    config.id            = id;
    config.baseAddress   = baseAddress;
    config.size          = size;
    config.readAccess    = readAccess;
    config.writeAccess   = writeAccess;
    config.executeAccess = executeAccess;
    config.enabled       = enabled;
    return config;
}

struct ViolationRecorder
{
    uint32_t calls{0U};
    uint32_t lastAddress{0U};
    uint32_t lastSize{0U};
    AccessType lastType{AccessType::Read};

    void onViolation(uint32_t address, uint32_t size, AccessType type)
    {
        ++calls;
        lastAddress = address;
        lastSize    = size;
        lastType    = type;
    }
};

class RegionManagerTest : public ::testing::Test
{
protected:
    RegionManager manager;
};

// ---- region table: add ------------------------------------------------------

TEST_F(RegionManagerTest, AddRegionStoresConfiguration)
{
    RegionConfig const config = makeRegion(1U, 0x1000U, 0x1000U, true, true, false);
    ASSERT_EQ(RegionResult::Ok, manager.addRegion(config));
    EXPECT_EQ(1U, manager.getRegionCount());

    RegionConfig stored;
    ASSERT_EQ(RegionResult::Ok, manager.getRegion(1U, stored));
    EXPECT_EQ(config.id, stored.id);
    EXPECT_EQ(config.baseAddress, stored.baseAddress);
    EXPECT_EQ(config.size, stored.size);
    EXPECT_TRUE(stored.readAccess);
    EXPECT_TRUE(stored.writeAccess);
    EXPECT_FALSE(stored.executeAccess);
    EXPECT_TRUE(stored.enabled);
}

TEST_F(RegionManagerTest, AddRegionRejectsIdZero)
{
    EXPECT_EQ(RegionResult::InvalidArgument, manager.addRegion(makeRegion(0U, 0x1000U, 0x1000U)));
    EXPECT_EQ(0U, manager.getRegionCount());
}

TEST_F(RegionManagerTest, AddRegionRejectsZeroSize)
{
    EXPECT_EQ(RegionResult::InvalidArgument, manager.addRegion(makeRegion(1U, 0x1000U, 0U)));
    EXPECT_EQ(0U, manager.getRegionCount());
}

TEST_F(RegionManagerTest, AddRegionRejectsNonPowerOfTwoSize)
{
    EXPECT_EQ(RegionResult::InvalidArgument, manager.addRegion(makeRegion(1U, 0x1000U, 0x1800U)));
    EXPECT_EQ(RegionResult::InvalidArgument, manager.addRegion(makeRegion(2U, 0x1000U, 0x3000U)));
    EXPECT_EQ(0U, manager.getRegionCount());
}

TEST_F(RegionManagerTest, AddRegionRejectsMisalignedBase)
{
    EXPECT_EQ(RegionResult::InvalidArgument, manager.addRegion(makeRegion(1U, 0x1001U, 0x1000U)));
    EXPECT_EQ(RegionResult::InvalidArgument, manager.addRegion(makeRegion(2U, 0x1800U, 0x1000U)));
    EXPECT_EQ(0U, manager.getRegionCount());
}

TEST_F(RegionManagerTest, AddRegionRejectsRangeOverflow)
{
    EXPECT_EQ(RegionResult::Overflow, manager.addRegion(makeRegion(1U, 0xFFFFF000U, 0x2000U)));
    EXPECT_EQ(0U, manager.getRegionCount());
}

TEST_F(RegionManagerTest, AddRegionAcceptsRegionEndingAtAddressSpaceLimit)
{
    RegionConfig const config = makeRegion(1U, 0xFFFFF000U, 0x1000U);
    EXPECT_EQ(RegionResult::Ok, manager.addRegion(config));
    EXPECT_EQ(1U, manager.getRegionCount());
}

TEST_F(RegionManagerTest, AddRegionRejectsDuplicateId)
{
    ASSERT_EQ(RegionResult::Ok, manager.addRegion(makeRegion(1U, 0x1000U, 0x1000U)));
    EXPECT_EQ(RegionResult::DuplicateId, manager.addRegion(makeRegion(1U, 0x2000U, 0x1000U)));
    EXPECT_EQ(1U, manager.getRegionCount());
}

TEST_F(RegionManagerTest, AddRegionRejectsOverlappingRanges)
{
    ASSERT_EQ(RegionResult::Ok, manager.addRegion(makeRegion(1U, 0x1000U, 0x2000U)));
    // Partial overlap at the lower end.
    EXPECT_EQ(RegionResult::InvalidArgument, manager.addRegion(makeRegion(2U, 0x2000U, 0x1000U)));
    // Fully contained region.
    EXPECT_EQ(RegionResult::InvalidArgument, manager.addRegion(makeRegion(3U, 0x1000U, 0x1000U)));
    // Enclosing region.
    EXPECT_EQ(RegionResult::InvalidArgument, manager.addRegion(makeRegion(4U, 0x0U, 0x4000U)));
    EXPECT_EQ(1U, manager.getRegionCount());
}

TEST_F(RegionManagerTest, AddRegionAcceptsAdjacentRanges)
{
    ASSERT_EQ(RegionResult::Ok, manager.addRegion(makeRegion(1U, 0x1000U, 0x1000U)));
    EXPECT_EQ(RegionResult::Ok, manager.addRegion(makeRegion(2U, 0x2000U, 0x1000U)));
    EXPECT_EQ(RegionResult::Ok, manager.addRegion(makeRegion(3U, 0x0U, 0x1000U)));
    EXPECT_EQ(3U, manager.getRegionCount());
}

TEST_F(RegionManagerTest, AddRegionFailsWhenTableIsFull)
{
    for (size_t index = 0U; index < MAX_REGIONS; ++index)
    {
        RegionConfig const config = makeRegion(
            static_cast<RegionId>(index + 1U), static_cast<uint32_t>(index * 0x1000U), 0x1000U);
        ASSERT_EQ(RegionResult::Ok, manager.addRegion(config));
    }
    EXPECT_EQ(MAX_REGIONS, manager.getRegionCount());

    RegionConfig const extra = makeRegion(
        static_cast<RegionId>(MAX_REGIONS + 1U),
        static_cast<uint32_t>(MAX_REGIONS * 0x1000U),
        0x1000U);
    EXPECT_EQ(RegionResult::FullRegionTable, manager.addRegion(extra));
}

// ---- region table: remove / update / get / clear ----------------------------

TEST_F(RegionManagerTest, RemoveRegion)
{
    ASSERT_EQ(RegionResult::Ok, manager.addRegion(makeRegion(1U, 0x1000U, 0x1000U)));
    ASSERT_EQ(RegionResult::Ok, manager.addRegion(makeRegion(2U, 0x2000U, 0x1000U)));

    EXPECT_EQ(RegionResult::Ok, manager.removeRegion(1U));
    EXPECT_EQ(1U, manager.getRegionCount());

    RegionConfig stored;
    EXPECT_EQ(RegionResult::NotFound, manager.getRegion(1U, stored));
    ASSERT_EQ(RegionResult::Ok, manager.getRegion(2U, stored));
    EXPECT_EQ(0x2000U, stored.baseAddress);
}

TEST_F(RegionManagerTest, RemoveUnknownRegionFails)
{
    EXPECT_EQ(RegionResult::NotFound, manager.removeRegion(7U));
}

TEST_F(RegionManagerTest, UpdateRegion)
{
    ASSERT_EQ(RegionResult::Ok, manager.addRegion(makeRegion(1U, 0x1000U, 0x1000U)));

    RegionConfig const updated = makeRegion(1U, 0x2000U, 0x2000U, false, true, true, false);
    EXPECT_EQ(RegionResult::Ok, manager.updateRegion(updated));
    EXPECT_EQ(1U, manager.getRegionCount());

    RegionConfig stored;
    ASSERT_EQ(RegionResult::Ok, manager.getRegion(1U, stored));
    EXPECT_EQ(0x2000U, stored.baseAddress);
    EXPECT_EQ(0x2000U, stored.size);
    EXPECT_FALSE(stored.readAccess);
    EXPECT_TRUE(stored.writeAccess);
    EXPECT_TRUE(stored.executeAccess);
    EXPECT_FALSE(stored.enabled);
}

TEST_F(RegionManagerTest, UpdateUnknownRegionFails)
{
    EXPECT_EQ(RegionResult::NotFound, manager.updateRegion(makeRegion(1U, 0x1000U, 0x1000U)));
}

TEST_F(RegionManagerTest, UpdateRegionRejectsInvalidConfiguration)
{
    ASSERT_EQ(RegionResult::Ok, manager.addRegion(makeRegion(1U, 0x1000U, 0x1000U)));

    EXPECT_EQ(RegionResult::InvalidArgument, manager.updateRegion(makeRegion(1U, 0x1000U, 0U)));
    EXPECT_EQ(
        RegionResult::InvalidArgument, manager.updateRegion(makeRegion(1U, 0x1001U, 0x1000U)));
    EXPECT_EQ(RegionResult::Overflow, manager.updateRegion(makeRegion(1U, 0xFFFFF000U, 0x2000U)));

    RegionConfig stored;
    ASSERT_EQ(RegionResult::Ok, manager.getRegion(1U, stored));
    EXPECT_EQ(0x1000U, stored.baseAddress);
    EXPECT_EQ(0x1000U, stored.size);
}

TEST_F(RegionManagerTest, UpdateRegionRejectsOverlapWithOtherRegion)
{
    ASSERT_EQ(RegionResult::Ok, manager.addRegion(makeRegion(1U, 0x1000U, 0x1000U)));
    ASSERT_EQ(RegionResult::Ok, manager.addRegion(makeRegion(2U, 0x2000U, 0x1000U)));

    EXPECT_EQ(
        RegionResult::InvalidArgument, manager.updateRegion(makeRegion(2U, 0x1800U, 0x1000U)));
}

TEST_F(RegionManagerTest, GetUnknownRegionFails)
{
    RegionConfig stored;
    EXPECT_EQ(RegionResult::NotFound, manager.getRegion(42U, stored));
}

TEST_F(RegionManagerTest, ClearRemovesAllRegions)
{
    ASSERT_EQ(RegionResult::Ok, manager.addRegion(makeRegion(1U, 0x1000U, 0x1000U)));
    ASSERT_EQ(RegionResult::Ok, manager.addRegion(makeRegion(2U, 0x2000U, 0x1000U)));

    manager.clear();
    EXPECT_EQ(0U, manager.getRegionCount());

    RegionConfig stored;
    EXPECT_EQ(RegionResult::NotFound, manager.getRegion(1U, stored));
    // The table is usable again after clear().
    EXPECT_EQ(RegionResult::Ok, manager.addRegion(makeRegion(3U, 0x3000U, 0x1000U)));
}

// ---- region lookup ---------------------------------------------------------

TEST_F(RegionManagerTest, FindRegionLocatesContainingRegion)
{
    ASSERT_EQ(RegionResult::Ok, manager.addRegion(makeRegion(1U, 0x1000U, 0x1000U)));
    ASSERT_EQ(RegionResult::Ok, manager.addRegion(makeRegion(2U, 0x2000U, 0x2000U)));
    ASSERT_EQ(RegionResult::Ok, manager.addRegion(makeRegion(3U, 0x4000U, 0x1000U)));

    RegionId id = 0U;
    ASSERT_EQ(RegionResult::Ok, manager.findRegion(0x1000U, id));
    EXPECT_EQ(1U, id);

    ASSERT_EQ(RegionResult::Ok, manager.findRegion(0x2FFFU, id));
    EXPECT_EQ(2U, id);

    ASSERT_EQ(RegionResult::Ok, manager.findRegion(0x4000U, id));
    EXPECT_EQ(3U, id);

    EXPECT_EQ(RegionResult::NotFound, manager.findRegion(0x5000U, id));
    EXPECT_EQ(RegionResult::NotFound, manager.findRegion(0x0U, id));
}

// ---- access checking -------------------------------------------------------

TEST_F(RegionManagerTest, ReadAccessIsAllowed)
{
    ASSERT_EQ(
        RegionResult::Ok, manager.addRegion(makeRegion(1U, 0x1000U, 0x1000U, true, false, false)));
    EXPECT_EQ(AccessResult::Allowed, manager.isAccessAllowed(0x1000U, 0x1000U, AccessType::Read));
    EXPECT_EQ(AccessResult::Allowed, manager.isAccessAllowed(0x1800U, 0x800U, AccessType::Read));
}

TEST_F(RegionManagerTest, MissingPermissionIsDenied)
{
    ASSERT_EQ(
        RegionResult::Ok, manager.addRegion(makeRegion(1U, 0x1000U, 0x1000U, true, false, false)));
    EXPECT_EQ(AccessResult::Denied, manager.isAccessAllowed(0x1000U, 0x100U, AccessType::Write));
    EXPECT_EQ(AccessResult::Denied, manager.isAccessAllowed(0x1000U, 0x100U, AccessType::Execute));
}

TEST_F(RegionManagerTest, WriteAndExecutePermissionsAreHonoured)
{
    ASSERT_EQ(
        RegionResult::Ok, manager.addRegion(makeRegion(1U, 0x1000U, 0x1000U, false, true, true)));
    EXPECT_EQ(AccessResult::Denied, manager.isAccessAllowed(0x1000U, 0x100U, AccessType::Read));
    EXPECT_EQ(AccessResult::Allowed, manager.isAccessAllowed(0x1000U, 0x100U, AccessType::Write));
    EXPECT_EQ(AccessResult::Allowed, manager.isAccessAllowed(0x1000U, 0x100U, AccessType::Execute));
}

TEST_F(RegionManagerTest, DisabledRegionDeniesAccess)
{
    ASSERT_EQ(
        RegionResult::Ok,
        manager.addRegion(makeRegion(1U, 0x1000U, 0x1000U, true, true, true, false)));
    EXPECT_EQ(AccessResult::Denied, manager.isAccessAllowed(0x1000U, 0x100U, AccessType::Read));
    EXPECT_EQ(AccessResult::Denied, manager.isAccessAllowed(0x1000U, 0x100U, AccessType::Write));
    EXPECT_EQ(AccessResult::Denied, manager.isAccessAllowed(0x1000U, 0x100U, AccessType::Execute));
}

TEST_F(RegionManagerTest, NoCoveringRegionDeniesAccess)
{
    EXPECT_EQ(AccessResult::Denied, manager.isAccessAllowed(0x1000U, 0x100U, AccessType::Read));

    ASSERT_EQ(
        RegionResult::Ok, manager.addRegion(makeRegion(1U, 0x1000U, 0x1000U, true, true, true)));
    EXPECT_EQ(AccessResult::Denied, manager.isAccessAllowed(0x2000U, 0x100U, AccessType::Read));
    EXPECT_EQ(AccessResult::Denied, manager.isAccessAllowed(0x800U, 0x100U, AccessType::Read));
}

TEST_F(RegionManagerTest, RangeSpanningTwoRegionsIsDenied)
{
    ASSERT_EQ(RegionResult::Ok, manager.addRegion(makeRegion(1U, 0x1000U, 0x1000U, true)));
    ASSERT_EQ(RegionResult::Ok, manager.addRegion(makeRegion(2U, 0x2000U, 0x1000U, true)));

    EXPECT_EQ(AccessResult::Allowed, manager.isAccessAllowed(0x1800U, 0x800U, AccessType::Read));
    EXPECT_EQ(AccessResult::Denied, manager.isAccessAllowed(0x1800U, 0x1000U, AccessType::Read));
}

TEST_F(RegionManagerTest, RangeOverflowIsInvalidArgument)
{
    ASSERT_EQ(RegionResult::Ok, manager.addRegion(makeRegion(1U, 0xFFFFF000U, 0x1000U, true)));

    EXPECT_EQ(
        AccessResult::Allowed, manager.isAccessAllowed(0xFFFFFF00U, 0x100U, AccessType::Read));
    EXPECT_EQ(
        AccessResult::InvalidArgument,
        manager.isAccessAllowed(0xFFFFFF00U, 0x200U, AccessType::Read));
    EXPECT_EQ(
        AccessResult::InvalidArgument,
        manager.isAccessAllowed(0xFFFFFFFFU, 0x2U, AccessType::Read));
    EXPECT_EQ(
        AccessResult::InvalidArgument, manager.isAccessAllowed(0x1000U, 0U, AccessType::Read));
}

TEST_F(RegionManagerTest, PermissionsAreEvaluatedPerRegion)
{
    ASSERT_EQ(
        RegionResult::Ok, manager.addRegion(makeRegion(1U, 0x1000U, 0x1000U, true, true, false)));
    ASSERT_EQ(
        RegionResult::Ok, manager.addRegion(makeRegion(2U, 0x2000U, 0x1000U, true, false, false)));

    EXPECT_EQ(AccessResult::Allowed, manager.isAccessAllowed(0x1000U, 0x100U, AccessType::Write));
    EXPECT_EQ(AccessResult::Denied, manager.isAccessAllowed(0x2000U, 0x100U, AccessType::Write));
}

// ---- violation counters and callback ---------------------------------------

TEST_F(RegionManagerTest, CheckAccessRecordsViolationsPerType)
{
    ASSERT_EQ(
        RegionResult::Ok, manager.addRegion(makeRegion(1U, 0x1000U, 0x1000U, true, false, false)));

    EXPECT_EQ(AccessResult::Denied, manager.checkAccess(0x1000U, 0x100U, AccessType::Write));
    EXPECT_EQ(AccessResult::Denied, manager.checkAccess(0x1100U, 0x100U, AccessType::Write));
    EXPECT_EQ(AccessResult::Denied, manager.checkAccess(0x1000U, 0x100U, AccessType::Execute));
    EXPECT_EQ(AccessResult::Denied, manager.checkAccess(0x2000U, 0x100U, AccessType::Read));

    EXPECT_EQ(4U, manager.getViolationCount());
    EXPECT_EQ(1U, manager.getViolationCount(AccessType::Read));
    EXPECT_EQ(2U, manager.getViolationCount(AccessType::Write));
    EXPECT_EQ(1U, manager.getViolationCount(AccessType::Execute));
}

TEST_F(RegionManagerTest, CheckAccessDoesNotRecordAllowedAccess)
{
    ASSERT_EQ(
        RegionResult::Ok, manager.addRegion(makeRegion(1U, 0x1000U, 0x1000U, true, true, true)));

    EXPECT_EQ(AccessResult::Allowed, manager.checkAccess(0x1000U, 0x100U, AccessType::Read));
    EXPECT_EQ(AccessResult::Allowed, manager.checkAccess(0x1000U, 0x100U, AccessType::Write));
    EXPECT_EQ(AccessResult::Allowed, manager.checkAccess(0x1000U, 0x100U, AccessType::Execute));
    EXPECT_EQ(0U, manager.getViolationCount());
}

TEST_F(RegionManagerTest, CheckAccessDoesNotRecordInvalidArguments)
{
    EXPECT_EQ(
        AccessResult::InvalidArgument, manager.checkAccess(0xFFFFFFFFU, 0x2U, AccessType::Read));
    EXPECT_EQ(0U, manager.getViolationCount());
    EXPECT_EQ(0U, manager.getViolationCount(AccessType::Read));
}

TEST_F(RegionManagerTest, ResetViolationCounters)
{
    manager.checkAccess(0x1000U, 0x100U, AccessType::Read);
    manager.checkAccess(0x1000U, 0x100U, AccessType::Write);
    ASSERT_EQ(2U, manager.getViolationCount());

    manager.resetViolationCounters();
    EXPECT_EQ(0U, manager.getViolationCount());
    EXPECT_EQ(0U, manager.getViolationCount(AccessType::Read));
    EXPECT_EQ(0U, manager.getViolationCount(AccessType::Write));
    EXPECT_EQ(0U, manager.getViolationCount(AccessType::Execute));
}

TEST_F(RegionManagerTest, ViolationCallbackIsInvokedOnDenial)
{
    ViolationRecorder recorder;
    manager.setViolationCallback(
        ViolationCallback::create<ViolationRecorder, &ViolationRecorder::onViolation>(recorder));

    manager.checkAccess(0x1000U, 0x200U, AccessType::Write);

    EXPECT_EQ(1U, recorder.calls);
    EXPECT_EQ(0x1000U, recorder.lastAddress);
    EXPECT_EQ(0x200U, recorder.lastSize);
    EXPECT_EQ(AccessType::Write, recorder.lastType);
}

TEST_F(RegionManagerTest, ViolationCallbackIsNotInvokedOnAllowedAccess)
{
    ASSERT_EQ(RegionResult::Ok, manager.addRegion(makeRegion(1U, 0x1000U, 0x1000U, true)));

    ViolationRecorder recorder;
    manager.setViolationCallback(
        ViolationCallback::create<ViolationRecorder, &ViolationRecorder::onViolation>(recorder));

    manager.checkAccess(0x1000U, 0x100U, AccessType::Read);
    EXPECT_EQ(0U, recorder.calls);
}

TEST_F(RegionManagerTest, DenialWithoutCallbackIsSafe)
{
    EXPECT_EQ(AccessResult::Denied, manager.checkAccess(0x1000U, 0x100U, AccessType::Read));
    EXPECT_EQ(1U, manager.getViolationCount());
}

// ---- MPU binding -----------------------------------------------------------

TEST_F(RegionManagerTest, ApplyToMpuFailsWithoutBoundMpu)
{
    ASSERT_EQ(RegionResult::Ok, manager.addRegion(makeRegion(1U, 0x1000U, 0x1000U)));
    EXPECT_FALSE(manager.applyToMpu());
    EXPECT_FALSE(manager.enable(true));
}

TEST_F(RegionManagerTest, ApplyToMpuConfiguresEnabledAndDisablesDisabledRegions)
{
    MockMemoryProtectionUnit mpu;
    manager.setMpu(&mpu);
    EXPECT_EQ(&mpu, manager.getMpu());

    RegionConfig const enabled  = makeRegion(1U, 0x1000U, 0x1000U, true, true, false, true);
    RegionConfig const disabled = makeRegion(2U, 0x2000U, 0x1000U, true, false, false, false);
    ASSERT_EQ(RegionResult::Ok, manager.addRegion(enabled));
    ASSERT_EQ(RegionResult::Ok, manager.addRegion(disabled));

    EXPECT_CALL(
        mpu,
        configureRegion(AllOf(
            Field(&RegionConfig::id, RegionId{1U}),
            Field(&RegionConfig::baseAddress, 0x1000U),
            Field(&RegionConfig::size, 0x1000U),
            Field(&RegionConfig::readAccess, true),
            Field(&RegionConfig::writeAccess, true),
            Field(&RegionConfig::executeAccess, false),
            Field(&RegionConfig::enabled, true))))
        .WillOnce(Return(true));
    EXPECT_CALL(mpu, disableRegion(Eq(RegionId{2U}))).WillOnce(Return(true));

    EXPECT_TRUE(manager.applyToMpu());
}

TEST_F(RegionManagerTest, ApplyToMpuReportsFailure)
{
    MockMemoryProtectionUnit mpu;
    manager.setMpu(&mpu);
    ASSERT_EQ(RegionResult::Ok, manager.addRegion(makeRegion(1U, 0x1000U, 0x1000U)));

    EXPECT_CALL(mpu, configureRegion(Field(&RegionConfig::id, RegionId{1U})))
        .WillOnce(Return(false));
    EXPECT_FALSE(manager.applyToMpu());
}

TEST_F(RegionManagerTest, EnableForwardsToBoundMpu)
{
    MockMemoryProtectionUnit mpu;
    manager.setMpu(&mpu);

    EXPECT_CALL(mpu, enable(true)).WillOnce(Return(true));
    EXPECT_TRUE(manager.enable(true));

    EXPECT_CALL(mpu, enable(false)).WillOnce(Return(false));
    EXPECT_FALSE(manager.enable(false));
}

TEST_F(RegionManagerTest, UnbindMpu)
{
    MockMemoryProtectionUnit mpu;
    manager.setMpu(&mpu);
    manager.setMpu(nullptr);
    EXPECT_EQ(nullptr, manager.getMpu());
    EXPECT_FALSE(manager.applyToMpu());
}

} // namespace
