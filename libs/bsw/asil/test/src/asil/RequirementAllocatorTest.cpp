/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <gtest/gtest.h>

#include <asil/RequirementAllocator.h>

namespace
{

using asil::AllocationStatus;
using asil::Asil;
using asil::RequirementAllocator;

class RequirementAllocatorTest : public ::testing::Test
{
protected:
    RequirementAllocator _allocator;
};

TEST_F(RequirementAllocatorTest, AddAndFind)
{
    EXPECT_TRUE(_allocator.empty());
    EXPECT_TRUE(_allocator.addRequirement(1U, Asil::D));
    EXPECT_TRUE(_allocator.addRequirement(2U, Asil::QM));
    EXPECT_EQ(_allocator.size(), 2U);
    EXPECT_TRUE(_allocator.contains(1U));
    EXPECT_FALSE(_allocator.contains(3U));

    asil::SafetyRequirement const* const requirement = _allocator.find(1U);
    ASSERT_NE(requirement, nullptr);
    EXPECT_EQ(requirement->id, 1U);
    EXPECT_EQ(requirement->asil, Asil::D);
    EXPECT_FALSE(requirement->decomposed);
    EXPECT_FALSE(requirement->independence);

    EXPECT_EQ(_allocator.find(3U), nullptr);
}

TEST_F(RequirementAllocatorTest, AddSafetyGoal)
{
    asil::SafetyGoal const goal{7U, Asil::C};
    EXPECT_TRUE(_allocator.addRequirement(goal));

    asil::SafetyRequirement const* const requirement = _allocator.find(7U);
    ASSERT_NE(requirement, nullptr);
    EXPECT_EQ(requirement->asil, Asil::C);
}

TEST_F(RequirementAllocatorTest, DuplicateIdRejected)
{
    ASSERT_TRUE(_allocator.addRequirement(1U, Asil::B));
    EXPECT_FALSE(_allocator.addRequirement(1U, Asil::D));
    EXPECT_EQ(_allocator.size(), 1U);

    asil::SafetyRequirement const* const requirement = _allocator.find(1U);
    ASSERT_NE(requirement, nullptr);
    EXPECT_EQ(requirement->asil, Asil::B);
}

TEST_F(RequirementAllocatorTest, CapacityIsBounded)
{
    for (std::uint32_t i = 0U; i < asil::MAX_REQUIREMENTS; ++i)
    {
        EXPECT_TRUE(_allocator.addRequirement(i, Asil::A));
    }
    EXPECT_TRUE(_allocator.full());
    EXPECT_EQ(_allocator.size(), asil::MAX_REQUIREMENTS);
    EXPECT_FALSE(_allocator.addRequirement(
        static_cast<std::uint32_t>(asil::MAX_REQUIREMENTS), Asil::A));
}

TEST_F(RequirementAllocatorTest, ClearResetsRegistry)
{
    ASSERT_TRUE(_allocator.addRequirement(1U, Asil::D));
    ASSERT_TRUE(_allocator.allocate(1U, 2U, Asil::C, 3U, Asil::A, true).isOk());

    _allocator.clear();

    EXPECT_TRUE(_allocator.empty());
    EXPECT_FALSE(_allocator.contains(1U));
    EXPECT_EQ(_allocator.findAllocation(1U), nullptr);
    EXPECT_EQ(_allocator.getAllocationCount(), 0U);
}

TEST_F(RequirementAllocatorTest, AllocateValidDecomposition)
{
    ASSERT_TRUE(_allocator.addRequirement(1U, Asil::D));
    asil::Allocation const allocation =
        _allocator.allocate(1U, 2U, Asil::C, 3U, Asil::A, true);

    ASSERT_TRUE(allocation.isOk());
    EXPECT_EQ(allocation.status, AllocationStatus::Ok);
    EXPECT_EQ(allocation.resultingAsil, Asil::D);
    EXPECT_EQ(_allocator.size(), 3U);

    asil::SafetyRequirement const* const parent = _allocator.find(1U);
    ASSERT_NE(parent, nullptr);
    EXPECT_TRUE(parent->decomposed);
    EXPECT_TRUE(parent->independence);
    EXPECT_EQ(parent->firstChildId, 2U);
    EXPECT_EQ(parent->secondChildId, 3U);

    asil::SafetyRequirement const* const first = _allocator.find(2U);
    ASSERT_NE(first, nullptr);
    EXPECT_EQ(first->asil, Asil::C);
    asil::SafetyRequirement const* const second = _allocator.find(3U);
    ASSERT_NE(second, nullptr);
    EXPECT_EQ(second->asil, Asil::A);

    asil::Allocation const* const stored = _allocator.findAllocation(1U);
    ASSERT_NE(stored, nullptr);
    EXPECT_EQ(stored->resultingAsil, Asil::D);
    EXPECT_EQ(_allocator.getAllocationCount(), 1U);
}

TEST_F(RequirementAllocatorTest, EveryStandardSchemeAllocatable)
{
    for (std::size_t i = 0U; i < asil::getSchemeCount(); ++i)
    {
        asil::SchemeInfo const* const info = asil::getScheme(i);
        ASSERT_NE(info, nullptr);
        SCOPED_TRACE(asil::toString(info->scheme));

        _allocator.clear();
        ASSERT_TRUE(_allocator.addRequirement(1U, info->parent));

        asil::Allocation const allocation =
            _allocator.allocate(1U, 2U, info->first, 3U, info->second, true);
        EXPECT_TRUE(allocation.isOk());
        EXPECT_EQ(allocation.resultingAsil, info->parent);
        EXPECT_EQ(_allocator.find(2U)->asil, info->first);
        EXPECT_EQ(_allocator.find(3U)->asil, info->second);
    }
}

TEST_F(RequirementAllocatorTest, InvalidSchemeRejected)
{
    ASSERT_TRUE(_allocator.addRequirement(1U, Asil::D));

    asil::Allocation const allocation =
        _allocator.allocate(1U, 2U, Asil::C, 3U, Asil::B, true);

    EXPECT_EQ(allocation.status, AllocationStatus::InvalidScheme);
    EXPECT_EQ(allocation.resultingAsil, Asil::C);
    EXPECT_EQ(_allocator.size(), 1U);
    EXPECT_FALSE(_allocator.find(1U)->decomposed);
    EXPECT_EQ(_allocator.findAllocation(1U), nullptr);
}

TEST_F(RequirementAllocatorTest, InsufficientAsilRejected)
{
    ASSERT_TRUE(_allocator.addRequirement(1U, Asil::D));

    asil::Allocation const allocation =
        _allocator.allocate(1U, 2U, Asil::A, 3U, Asil::A, true);

    EXPECT_EQ(allocation.status, AllocationStatus::AsilInsufficient);
    EXPECT_EQ(allocation.resultingAsil, Asil::B);
    EXPECT_EQ(_allocator.size(), 1U);
}

TEST_F(RequirementAllocatorTest, MissingIndependenceRejected)
{
    ASSERT_TRUE(_allocator.addRequirement(1U, Asil::D));

    asil::Allocation const allocation =
        _allocator.allocate(1U, 2U, Asil::C, 3U, Asil::A, false);

    EXPECT_EQ(allocation.status, AllocationStatus::MissingIndependence);
    EXPECT_EQ(allocation.resultingAsil, Asil::D);
    EXPECT_EQ(_allocator.size(), 1U);
}

TEST_F(RequirementAllocatorTest, UnknownParentRejected)
{
    asil::Allocation const allocation =
        _allocator.allocate(9U, 2U, Asil::C, 3U, Asil::A, true);

    EXPECT_EQ(allocation.status, AllocationStatus::UnknownRequirement);
    EXPECT_EQ(_allocator.size(), 0U);
}

TEST_F(RequirementAllocatorTest, DuplicateChildIdsRejected)
{
    ASSERT_TRUE(_allocator.addRequirement(1U, Asil::D));
    ASSERT_TRUE(_allocator.addRequirement(2U, Asil::B));

    asil::Allocation allocation = _allocator.allocate(1U, 2U, Asil::C, 3U, Asil::A, true);
    EXPECT_EQ(allocation.status, AllocationStatus::DuplicateId);

    allocation = _allocator.allocate(1U, 4U, Asil::C, 4U, Asil::A, true);
    EXPECT_EQ(allocation.status, AllocationStatus::DuplicateId);

    EXPECT_EQ(_allocator.size(), 2U);
    EXPECT_FALSE(_allocator.find(1U)->decomposed);
}

TEST_F(RequirementAllocatorTest, ParentCanOnlyBeDecomposedOnce)
{
    ASSERT_TRUE(_allocator.addRequirement(1U, Asil::D));
    ASSERT_TRUE(_allocator.allocate(1U, 2U, Asil::C, 3U, Asil::A, true).isOk());

    asil::Allocation const allocation = _allocator.allocate(1U, 4U, Asil::B, 5U, Asil::A, true);

    EXPECT_EQ(allocation.status, AllocationStatus::AlreadyDecomposed);
    EXPECT_EQ(_allocator.size(), 3U);
}

TEST_F(RequirementAllocatorTest, AllocationRespectsCapacity)
{
    for (std::uint32_t i = 0U; i < (asil::MAX_REQUIREMENTS - 1U); ++i)
    {
        ASSERT_TRUE(_allocator.addRequirement(i, Asil::D));
    }
    ASSERT_TRUE(_allocator.addRequirement(100U, Asil::D));
    ASSERT_TRUE(_allocator.full());

    asil::Allocation const allocation =
        _allocator.allocate(100U, 200U, Asil::C, 201U, Asil::A, true);

    EXPECT_EQ(allocation.status, AllocationStatus::CapacityExceeded);
    EXPECT_EQ(_allocator.size(), asil::MAX_REQUIREMENTS);
}

TEST_F(RequirementAllocatorTest, QmParentCannotBeDecomposed)
{
    ASSERT_TRUE(_allocator.addRequirement(1U, Asil::QM));

    asil::Allocation const allocation =
        _allocator.allocate(1U, 2U, Asil::A, 3U, Asil::QM, true);

    EXPECT_EQ(allocation.status, AllocationStatus::InvalidScheme);
    EXPECT_EQ(_allocator.size(), 1U);
}

TEST_F(RequirementAllocatorTest, QmChildIsRegistered)
{
    ASSERT_TRUE(_allocator.addRequirement(1U, Asil::A));

    asil::Allocation const allocation =
        _allocator.allocate(1U, 2U, Asil::A, 3U, Asil::QM, true);

    EXPECT_TRUE(allocation.isOk());
    asil::SafetyRequirement const* const child = _allocator.find(3U);
    ASSERT_NE(child, nullptr);
    EXPECT_EQ(child->asil, Asil::QM);
}

TEST_F(RequirementAllocatorTest, ChildrenCanBeDecomposedAgain)
{
    ASSERT_TRUE(_allocator.addRequirement(1U, Asil::D));
    ASSERT_TRUE(_allocator.allocate(1U, 2U, Asil::C, 3U, Asil::A, true).isOk());

    asil::Allocation const allocation = _allocator.allocate(2U, 4U, Asil::B, 5U, Asil::A, true);

    EXPECT_TRUE(allocation.isOk());
    EXPECT_EQ(allocation.resultingAsil, Asil::C);
    EXPECT_EQ(_allocator.size(), 5U);
    EXPECT_EQ(_allocator.getAllocationCount(), 2U);
    EXPECT_NE(_allocator.findAllocation(2U), nullptr);
}

} // namespace
