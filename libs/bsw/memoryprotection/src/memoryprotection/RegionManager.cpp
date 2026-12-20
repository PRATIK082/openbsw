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

namespace memoryprotection
{

namespace
{

/// Exclusive upper bound of the 32-bit address space.
constexpr uint64_t ADDRESS_SPACE_SIZE = 0x1'0000'0000ULL;

uint64_t regionEnd(RegionConfig const& config)
{
    return static_cast<uint64_t>(config.baseAddress) + static_cast<uint64_t>(config.size);
}

bool contains(RegionConfig const& config, uint32_t address, uint64_t end)
{
    return (static_cast<uint64_t>(address) >= static_cast<uint64_t>(config.baseAddress))
           && (end <= regionEnd(config));
}

bool hasPermission(RegionConfig const& config, AccessType type)
{
    switch (type)
    {
        case AccessType::Read:    return config.readAccess;
        case AccessType::Write:   return config.writeAccess;
        case AccessType::Execute: return config.executeAccess;
        default:                  return false;
    }
}

bool isValidType(AccessType type)
{
    return (type == AccessType::Read) || (type == AccessType::Write)
           || (type == AccessType::Execute);
}

} // namespace

// ---- region table -----------------------------------------------------------

RegionResult RegionManager::addRegion(RegionConfig const& config)
{
    RegionResult const validation = validate(config);
    if (validation != RegionResult::Ok)
    {
        return validation;
    }
    if (find(config.id) != nullptr)
    {
        return RegionResult::DuplicateId;
    }
    if (overlaps(config, config.id))
    {
        return RegionResult::InvalidArgument;
    }
    if (_regionCount >= MAX_REGIONS)
    {
        return RegionResult::FullRegionTable;
    }

    _regions[_regionCount] = config;
    ++_regionCount;
    return RegionResult::Ok;
}

RegionResult RegionManager::removeRegion(RegionId id)
{
    for (uint16_t index = 0U; index < _regionCount; ++index)
    {
        if (_regions[index].id == id)
        {
            for (uint16_t next = static_cast<uint16_t>(index + 1U); next < _regionCount; ++next)
            {
                _regions[next - 1U] = _regions[next];
            }
            --_regionCount;
            _regions[_regionCount] = RegionConfig{};
            return RegionResult::Ok;
        }
    }
    return RegionResult::NotFound;
}

RegionResult RegionManager::updateRegion(RegionConfig const& config)
{
    RegionConfig* region = find(config.id);
    if (region == nullptr)
    {
        return RegionResult::NotFound;
    }

    RegionResult const validation = validate(config);
    if (validation != RegionResult::Ok)
    {
        return validation;
    }
    if (overlaps(config, config.id))
    {
        return RegionResult::InvalidArgument;
    }

    *region = config;
    return RegionResult::Ok;
}

RegionResult RegionManager::getRegion(RegionId id, RegionConfig& config) const
{
    RegionConfig const* region = find(id);
    if (region == nullptr)
    {
        return RegionResult::NotFound;
    }
    config = *region;
    return RegionResult::Ok;
}

void RegionManager::clear()
{
    _regions     = decltype(_regions){};
    _regionCount = 0U;
}

RegionResult RegionManager::findRegion(uint32_t address, RegionId& id) const
{
    RegionConfig const* best = nullptr;
    for (uint16_t index = 0U; index < _regionCount; ++index)
    {
        RegionConfig const& region = _regions[index];
        if (contains(region, address, static_cast<uint64_t>(address) + 1U))
        {
            if ((best == nullptr) || (region.size < best->size))
            {
                best = &region;
            }
        }
    }

    if (best == nullptr)
    {
        return RegionResult::NotFound;
    }
    id = best->id;
    return RegionResult::Ok;
}

// ---- access checking --------------------------------------------------------

AccessResult RegionManager::isAccessAllowed(uint32_t address, uint32_t size, AccessType type) const
{
    if ((size == 0U) || !isValidType(type))
    {
        return AccessResult::InvalidArgument;
    }

    uint64_t const end = static_cast<uint64_t>(address) + static_cast<uint64_t>(size);
    if (end > ADDRESS_SPACE_SIZE)
    {
        return AccessResult::InvalidArgument;
    }

    RegionConfig const* best = nullptr;
    for (uint16_t index = 0U; index < _regionCount; ++index)
    {
        RegionConfig const& region = _regions[index];
        if (!region.enabled)
        {
            continue;
        }
        if (contains(region, address, end))
        {
            if ((best == nullptr) || (region.size < best->size))
            {
                best = &region;
            }
        }
    }

    if (best == nullptr)
    {
        return AccessResult::Denied;
    }
    return hasPermission(*best, type) ? AccessResult::Allowed : AccessResult::Denied;
}

AccessResult RegionManager::checkAccess(uint32_t address, uint32_t size, AccessType type)
{
    AccessResult const result = isAccessAllowed(address, size, type);
    if (result == AccessResult::Denied)
    {
        recordViolation(address, size, type);
    }
    return result;
}

// ---- violation diagnostics --------------------------------------------------

uint32_t RegionManager::getViolationCount(AccessType type) const
{
    if (!isValidType(type))
    {
        return 0U;
    }
    return _violationCounts[static_cast<size_t>(type)];
}

void RegionManager::resetViolationCounters()
{
    _violationCounts = decltype(_violationCounts){};
    _totalViolations = 0U;
}

void RegionManager::recordViolation(uint32_t address, uint32_t size, AccessType type)
{
    size_t const index = static_cast<size_t>(type);
    if (index < _violationCounts.size())
    {
        ++_violationCounts[index];
    }
    ++_totalViolations;

    if (_violationCallback.is_valid())
    {
        _violationCallback(address, size, type);
    }
}

// ---- MPU control ------------------------------------------------------------

bool RegionManager::applyToMpu()
{
    if (_mpu == nullptr)
    {
        return false;
    }

    bool ok = true;
    for (uint16_t index = 0U; index < _regionCount; ++index)
    {
        RegionConfig const& region = _regions[index];
        if (region.enabled)
        {
            ok = _mpu->configureRegion(region) && ok;
        }
        else
        {
            ok = _mpu->disableRegion(region.id) && ok;
        }
    }
    return ok;
}

bool RegionManager::enable(bool enabled)
{
    if (_mpu == nullptr)
    {
        return false;
    }
    return _mpu->enable(enabled);
}

// ---- private helpers --------------------------------------------------------

RegionConfig* RegionManager::find(RegionId id)
{
    for (uint16_t index = 0U; index < _regionCount; ++index)
    {
        if (_regions[index].id == id)
        {
            return &_regions[index];
        }
    }
    return nullptr;
}

RegionConfig const* RegionManager::find(RegionId id) const
{
    for (uint16_t index = 0U; index < _regionCount; ++index)
    {
        if (_regions[index].id == id)
        {
            return &_regions[index];
        }
    }
    return nullptr;
}

RegionResult RegionManager::validate(RegionConfig const& config)
{
    if (config.id == 0U)
    {
        return RegionResult::InvalidArgument;
    }
    if (config.size == 0U)
    {
        return RegionResult::InvalidArgument;
    }
    if ((config.size & (config.size - 1U)) != 0U)
    {
        return RegionResult::InvalidArgument;
    }
    if ((config.baseAddress % PAGE_SIZE) != 0U)
    {
        return RegionResult::InvalidArgument;
    }
    if (regionEnd(config) > ADDRESS_SPACE_SIZE)
    {
        return RegionResult::Overflow;
    }
    return RegionResult::Ok;
}

bool RegionManager::overlaps(RegionConfig const& config, RegionId ignoreId) const
{
    uint64_t const begin = static_cast<uint64_t>(config.baseAddress);
    uint64_t const end   = regionEnd(config);

    for (uint16_t index = 0U; index < _regionCount; ++index)
    {
        RegionConfig const& other = _regions[index];
        if (other.id == ignoreId)
        {
            continue;
        }
        uint64_t const otherBegin = static_cast<uint64_t>(other.baseAddress);
        uint64_t const otherEnd   = regionEnd(other);
        if ((begin < otherEnd) && (otherBegin < end))
        {
            return true;
        }
    }
    return false;
}

} // namespace memoryprotection
