/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <asil/RequirementAllocator.h>

namespace asil
{

void RequirementAllocator::clear()
{
    _requirements.fill(SafetyRequirement{});
    _count = 0U;
    _allocations.fill(Allocation{});
    _allocationCount = 0U;
}

bool RequirementAllocator::addRequirement(SafetyGoal const& goal)
{
    return addRequirement(goal.id, goal.asil);
}

bool RequirementAllocator::addRequirement(std::uint32_t id, Asil asil)
{
    if (contains(id) || (_count >= MAX_REQUIREMENTS))
    {
        return false;
    }
    SafetyRequirement requirement{};
    requirement.id   = id;
    requirement.asil = asil;
    _requirements[_count] = requirement;
    ++_count;
    return true;
}

bool RequirementAllocator::contains(std::uint32_t id) const noexcept
{
    return find(id) != nullptr;
}

SafetyRequirement const* RequirementAllocator::find(std::uint32_t id) const noexcept
{
    for (std::size_t i = 0U; i < _count; ++i)
    {
        if (_requirements[i].id == id)
        {
            return &_requirements[i];
        }
    }
    return nullptr;
}

SafetyRequirement* RequirementAllocator::findMutable(std::uint32_t id) noexcept
{
    for (std::size_t i = 0U; i < _count; ++i)
    {
        if (_requirements[i].id == id)
        {
            return &_requirements[i];
        }
    }
    return nullptr;
}

Allocation RequirementAllocator::allocate(std::uint32_t parentId,
                                          std::uint32_t firstId,
                                          Asil firstAsil,
                                          std::uint32_t secondId,
                                          Asil secondAsil,
                                          bool independence)
{
    Allocation allocation{};
    allocation.parentId     = parentId;
    allocation.firstId      = firstId;
    allocation.secondId     = secondId;
    allocation.firstAsil    = firstAsil;
    allocation.secondAsil   = secondAsil;
    allocation.independence = independence;

    SafetyRequirement* const parent = findMutable(parentId);
    if (parent == nullptr)
    {
        allocation.status = AllocationStatus::UnknownRequirement;
        return allocation;
    }
    if (parent->decomposed)
    {
        allocation.status = AllocationStatus::AlreadyDecomposed;
        return allocation;
    }
    if ((firstId == secondId) || contains(firstId) || contains(secondId))
    {
        allocation.status = AllocationStatus::DuplicateId;
        return allocation;
    }
    if ((_count + 2U) > MAX_REQUIREMENTS || _allocationCount >= MAX_REQUIREMENTS)
    {
        allocation.status = AllocationStatus::CapacityExceeded;
        return allocation;
    }

    DecompositionResult const validation =
        validateDecomposition(parent->asil, firstAsil, secondAsil, independence);
    allocation.resultingAsil = validation.attainable;

    switch (validation.status)
    {
        case Result::InvalidScheme:
            allocation.status = AllocationStatus::InvalidScheme;
            return allocation;
        case Result::MissingIndependence:
            allocation.status = AllocationStatus::MissingIndependence;
            return allocation;
        case Result::AsilInsufficient:
            allocation.status = AllocationStatus::AsilInsufficient;
            return allocation;
        case Result::Ok: break;
    }

    SafetyRequirement first{};
    first.id   = firstId;
    first.asil = firstAsil;
    _requirements[_count] = first;
    ++_count;

    SafetyRequirement second{};
    second.id   = secondId;
    second.asil = secondAsil;
    _requirements[_count] = second;
    ++_count;

    parent->decomposed    = true;
    parent->independence  = independence;
    parent->firstChildId  = firstId;
    parent->secondChildId = secondId;

    allocation.status = AllocationStatus::Ok;
    _allocations[_allocationCount] = allocation;
    ++_allocationCount;
    return allocation;
}

Allocation const* RequirementAllocator::findAllocation(std::uint32_t parentId) const noexcept
{
    for (std::size_t i = 0U; i < _allocationCount; ++i)
    {
        if (_allocations[i].parentId == parentId)
        {
            return &_allocations[i];
        }
    }
    return nullptr;
}

} // namespace asil
