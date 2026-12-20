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
 * \ingroup asil
 */

#pragma once

#include <asil/Asil.h>

#include <cstddef>
#include <cstdint>

#include <etl/array.h>

namespace asil
{

/// Maximum number of requirements held by a RequirementAllocator.
static constexpr std::size_t MAX_REQUIREMENTS = 16U;

/// Top-level safety goal (ISO 26262-3).
struct SafetyGoal
{
    std::uint32_t id{0U};
    Asil asil{Asil::QM};
};

/// A safety requirement (or element) registered in a RequirementAllocator.
struct SafetyRequirement
{
    std::uint32_t id{0U};
    Asil asil{Asil::QM};
    /// true once the requirement has been decomposed into two children.
    bool decomposed{false};
    /// true if the two children of the decomposition are independent.
    bool independence{false};
    /// Children of the decomposition (valid when decomposed is true).
    std::uint32_t firstChildId{0U};
    std::uint32_t secondChildId{0U};
};

/// Status of a RequirementAllocator::allocate() request.
enum class AllocationStatus : std::uint8_t
{
    Ok,
    InvalidScheme,
    MissingIndependence,
    AsilInsufficient,
    UnknownRequirement,
    DuplicateId,
    AlreadyDecomposed,
    CapacityExceeded
};

/// Outcome of a RequirementAllocator::allocate() request.
struct Allocation
{
    std::uint32_t parentId{0U};
    std::uint32_t firstId{0U};
    std::uint32_t secondId{0U};
    Asil firstAsil{Asil::QM};
    Asil secondAsil{Asil::QM};
    bool independence{false};
    /// ASIL jointly attained by the two allocated elements.
    Asil resultingAsil{Asil::QM};
    AllocationStatus status{AllocationStatus::InvalidScheme};

    bool isOk() const noexcept { return status == AllocationStatus::Ok; }
};

/**
 * Fixed-capacity registry of safety requirements and their ASIL decompositions.
 *
 * Requirements are identified by a caller-chosen id. A requirement can be
 * decomposed once into two child requirements; the children may themselves be
 * decomposed later. The registry uses no dynamic memory.
 */
class RequirementAllocator
{
public:
    RequirementAllocator() = default;

    /// Remove all requirements and allocations.
    void clear();

    /// Register a safety goal as requirement. See addRequirement().
    bool addRequirement(SafetyGoal const& goal);

    /// Register a requirement. Returns false if the id is already used or the
    /// registry is full.
    bool addRequirement(std::uint32_t id, Asil asil);

    bool contains(std::uint32_t id) const noexcept;
    /// Requirement with \p id, or nullptr.
    SafetyRequirement const* find(std::uint32_t id) const noexcept;
    std::size_t size() const noexcept { return _count; }
    bool empty() const noexcept { return _count == 0U; }
    bool full() const noexcept { return _count >= MAX_REQUIREMENTS; }

    /// Decompose \p parentId into two independent elements.
    ///
    /// The parent must be registered and not yet decomposed, and the two child
    /// ids must be distinct and unused. On success the children are registered
    /// with their ASILs and the parent is marked decomposed; on failure the
    /// registry is unchanged. Checks are applied in this order:
    /// UnknownRequirement, AlreadyDecomposed, DuplicateId, CapacityExceeded,
    /// InvalidScheme, AsilInsufficient, MissingIndependence.
    Allocation allocate(std::uint32_t parentId,
                        std::uint32_t firstId,
                        Asil firstAsil,
                        std::uint32_t secondId,
                        Asil secondAsil,
                        bool independence);

    /// Allocation record of a decomposed requirement, or nullptr.
    Allocation const* findAllocation(std::uint32_t parentId) const noexcept;

    std::size_t getAllocationCount() const noexcept { return _allocationCount; }

private:
    SafetyRequirement* findMutable(std::uint32_t id) noexcept;

    etl::array<SafetyRequirement, MAX_REQUIREMENTS> _requirements{};
    std::size_t _count{0U};
    etl::array<Allocation, MAX_REQUIREMENTS> _allocations{};
    std::size_t _allocationCount{0U};
};

} // namespace asil
