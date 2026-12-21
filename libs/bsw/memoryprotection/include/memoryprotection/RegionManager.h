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
 * \ingroup memoryprotection
 * \req SYS-MW-005 Memory protection region bookkeeping and MPU binding.
 * \trace TEST: RegionManagerTest (libs/bsw/memoryprotection/test)
 */

#pragma once

#include <cstddef>
#include <cstdint>

#include <etl/array.h>
#include <etl/delegate.h>

namespace memoryprotection
{

/// Identifier of a memory protection region. The value 0 is reserved and
/// never identifies a valid region.
using RegionId = uint16_t;

/// Maximum number of regions tracked by one RegionManager.
static constexpr size_t MAX_REGIONS = 16U;

/// Granularity and alignment of a region base address (4 KiB page).
static constexpr uint32_t PAGE_SIZE = 4096U;

/// Kind of memory access checked by the RegionManager.
enum class AccessType : uint8_t
{
    Read,
    Write,
    Execute
};

/// Result of an access check.
enum class AccessResult : uint8_t
{
    /// The range is fully covered by an enabled region with the requested permission.
    Allowed,
    /// The range is not covered, or the covering region lacks the permission.
    Denied,
    /// The range is empty, wraps around the address space, or the type is unknown.
    InvalidArgument
};

/// Result of a region table operation.
enum class RegionResult : uint8_t
{
    Ok,
    /// The configuration is invalid (id 0, size 0, non power-of-two size,
    /// misaligned base address, or overlapping range).
    InvalidArgument,
    /// A region with the same id is already registered.
    DuplicateId,
    /// The region table has no free slot.
    FullRegionTable,
    /// The region range exceeds the 32-bit address space.
    Overflow,
    /// No region with the given id exists.
    NotFound
};

/// Configuration of one memory protection region.
struct RegionConfig
{
    RegionId id{0U};
    uint32_t baseAddress{0U};
    uint32_t size{0U};
    bool readAccess{false};
    bool writeAccess{false};
    bool executeAccess{false};
    bool enabled{true};
};

/// Abstract binding to a hardware memory protection unit.
class IMemoryProtectionUnit
{
public:
    virtual ~IMemoryProtectionUnit() = default;

    /// Program one region. Returns false on hardware failure.
    virtual bool configureRegion(RegionConfig const& config) = 0;
    /// Disable one region. Returns false on hardware failure.
    virtual bool disableRegion(RegionId id)                  = 0;
    /// Globally enable or disable memory protection.
    virtual bool enable(bool enabled)                        = 0;
};

/// Callback invoked for every denied access.
using ViolationCallback = etl::delegate<void(uint32_t address, uint32_t size, AccessType type)>;

/**
 * Bookkeeping of memory protection regions with access checking.
 *
 * The manager owns a bounded region table (no dynamic allocation), validates
 * region configurations, answers access queries and forwards the table to an
 * optional IMemoryProtectionUnit. It is not internally synchronized; callers
 * are responsible for serializing concurrent use.
 *
 * Region rules:
 * - id 0 is invalid, ids are unique.
 * - size must be non-zero and a power of two.
 * - baseAddress must be aligned to PAGE_SIZE.
 * - baseAddress + size must not exceed the 32-bit address space.
 * - regions must not overlap.
 *
 * Access rules:
 * - address + size is checked for wrap-around with 64-bit arithmetic.
 * - The range must be fully contained in a single enabled region.
 * - That region must carry the permission for the access type.
 * - If several enabled regions contain the range, the smallest one wins.
 */
class RegionManager
{
public:
    RegionManager() = default;

    RegionManager(RegionManager const&)            = delete;
    RegionManager& operator=(RegionManager const&) = delete;

    // ---- MPU binding --------------------------------------------------------

    /// Bind (or unbind with nullptr) the underlying memory protection unit.
    void setMpu(IMemoryProtectionUnit* mpu) { _mpu = mpu; }

    IMemoryProtectionUnit* getMpu() const { return _mpu; }

    // ---- region table -------------------------------------------------------

    /// Add a region. Rejects invalid ids, sizes, alignments, overflows,
    /// duplicates and overlapping ranges.
    RegionResult addRegion(RegionConfig const& config);
    /// Remove a region. Returns NotFound for unknown ids.
    RegionResult removeRegion(RegionId id);
    /// Replace the configuration of an existing region (matched by id).
    RegionResult updateRegion(RegionConfig const& config);
    /// Copy the configuration of a region into \p config.
    RegionResult getRegion(RegionId id, RegionConfig& config) const;

    /// Number of currently registered regions.
    uint16_t getRegionCount() const { return _regionCount; }

    /// Remove all regions. MPU binding, callback and counters are kept.
    void clear();

    /// Find the smallest region containing \p address (enabled or not).
    /// On success \p id is set and Ok is returned.
    RegionResult findRegion(uint32_t address, RegionId& id) const;

    // ---- access checking ----------------------------------------------------

    /// Check whether [address, address + size) may be accessed.
    /// Does not record violations.
    AccessResult isAccessAllowed(uint32_t address, uint32_t size, AccessType type) const;
    /// Like isAccessAllowed(), but records a violation for denied accesses.
    AccessResult checkAccess(uint32_t address, uint32_t size, AccessType type);

    // ---- violation diagnostics ----------------------------------------------

    /// Total number of recorded violations.
    uint32_t getViolationCount() const { return _totalViolations; }

    /// Number of recorded violations for one access type.
    uint32_t getViolationCount(AccessType type) const;
    /// Reset all violation counters.
    void resetViolationCounters();

    /// Optional callback invoked synchronously for every recorded violation.
    void setViolationCallback(ViolationCallback callback) { _violationCallback = callback; }

    // ---- MPU control --------------------------------------------------------

    /// Push the region table to the bound MPU: enabled regions are
    /// configured, disabled regions are disabled. Returns false if no MPU is
    /// bound or if any operation failed.
    bool applyToMpu();
    /// Globally enable or disable the bound MPU. Returns false if no MPU is
    /// bound or if the operation failed.
    bool enable(bool enabled);

private:
    RegionConfig* find(RegionId id);
    RegionConfig const* find(RegionId id) const;
    static RegionResult validate(RegionConfig const& config);
    bool overlaps(RegionConfig const& config, RegionId ignoreId) const;
    void recordViolation(uint32_t address, uint32_t size, AccessType type);

    etl::array<RegionConfig, MAX_REGIONS> _regions{};
    uint16_t _regionCount{0U};
    IMemoryProtectionUnit* _mpu{nullptr};
    ViolationCallback _violationCallback{};
    etl::array<uint32_t, 3U> _violationCounts{};
    uint32_t _totalViolations{0U};
};

} // namespace memoryprotection
