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
 * \ingroup fmeda
 */

#include <fmeda/FmedaEngine.h>

#include <cstring>

namespace fmeda
{
namespace
{

Result copyName(etl::istring& destination, char const* source)
{
    if (source == nullptr)
    {
        destination.clear();
        return Result::Ok;
    }

    std::size_t const length = std::strlen(source);
    if (length > destination.capacity())
    {
        return Result::InvalidArgument;
    }

    destination.assign(source, source + length);
    return Result::Ok;
}

FailureMode* findFailureMode(HardwareElement& element, Id id) noexcept
{
    for (FailureMode& failureMode : element.failureModes)
    {
        if (failureMode.id == id)
        {
            return &failureMode;
        }
    }
    return nullptr;
}

FailureMode const* findFailureMode(HardwareElement const& element, Id id) noexcept
{
    for (FailureMode const& failureMode : element.failureModes)
    {
        if (failureMode.id == id)
        {
            return &failureMode;
        }
    }
    return nullptr;
}

SafetyMechanism* findSafetyMechanism(HardwareElement& element, Id id) noexcept
{
    for (SafetyMechanism& safetyMechanism : element.safetyMechanisms)
    {
        if (safetyMechanism.id == id)
        {
            return &safetyMechanism;
        }
    }
    return nullptr;
}

SafetyMechanism const* findSafetyMechanism(HardwareElement const& element, Id id) noexcept
{
    for (SafetyMechanism const& safetyMechanism : element.safetyMechanisms)
    {
        if (safetyMechanism.id == id)
        {
            return &safetyMechanism;
        }
    }
    return nullptr;
}

bool isValidClassification(FailureModeClass classification) noexcept
{
    return classification <= FailureModeClass::Excluded;
}

/// Per-mille ratio of \p part to \p whole, rounded half up. 1000 if whole is 0.
std::uint16_t toPermille(std::uint64_t part, std::uint64_t whole) noexcept
{
    if (whole == 0U)
    {
        return PERMILLE_100_PERCENT;
    }
    return static_cast<std::uint16_t>(((part * 1000U) + (whole / 2U)) / whole);
}

Result calculateElement(HardwareElement const& element, Metrics& metrics)
{
    std::uint64_t total            = 0U;
    std::uint64_t safe             = 0U;
    std::uint64_t singlePoint      = 0U;
    std::uint64_t residual         = 0U;
    std::uint64_t multipleDetected = 0U;
    std::uint64_t multipleLatent   = 0U;

    for (FailureMode const& failureMode : element.failureModes)
    {
        if (failureMode.classification == FailureModeClass::Excluded)
        {
            continue;
        }

        std::uint32_t const rate = failureMode.failureRateFit;
        total += rate;

        if (failureMode.classification == FailureModeClass::Safe)
        {
            safe += rate;
            continue;
        }

        std::uint8_t coverage = 0U;
        if (failureMode.safetyMechanismId.has_value())
        {
            SafetyMechanism const* const safetyMechanism
                = findSafetyMechanism(element, failureMode.safetyMechanismId.value());
            if (safetyMechanism == nullptr)
            {
                return Result::InvalidArgument;
            }
            if (safetyMechanism->coveragePercent > 100U)
            {
                return Result::InvalidArgument;
            }

            coverage = safetyMechanism->coveragePercent;

            // Only a latent fault detection mechanism can cover latent faults.
            if ((failureMode.classification == FailureModeClass::MultiplePointLatent)
                && !safetyMechanism->isLatentDetection)
            {
                coverage = 0U;
            }
        }

        std::uint32_t const covered = static_cast<std::uint32_t>(
            ((static_cast<std::uint64_t>(rate) * coverage) + 50U) / 100U);
        std::uint32_t const uncovered = rate - covered;
        multipleDetected += covered;

        switch (failureMode.classification)
        {
            case FailureModeClass::SinglePoint:
            {
                singlePoint += uncovered;
                break;
            }
            case FailureModeClass::Residual:
            {
                residual += uncovered;
                break;
            }
            case FailureModeClass::MultiplePointDetected:
            {
                multipleDetected += uncovered;
                break;
            }
            case FailureModeClass::MultiplePointLatent:
            {
                multipleLatent += uncovered;
                break;
            }
            default:
            {
                return Result::InvalidArgument;
            }
        }
    }

    if (total > UINT32_MAX)
    {
        return Result::Overflow;
    }

    if ((element.failureRateFit != 0U) && (element.failureRateFit != total))
    {
        return Result::InvalidArgument;
    }

    Metrics result;
    result.totalFit                 = static_cast<std::uint32_t>(total);
    result.safeFit                  = static_cast<std::uint32_t>(safe);
    result.singlePointFit           = static_cast<std::uint32_t>(singlePoint);
    result.residualFit              = static_cast<std::uint32_t>(residual);
    result.multiplePointDetectedFit = static_cast<std::uint32_t>(multipleDetected);
    result.multiplePointLatentFit   = static_cast<std::uint32_t>(multipleLatent);
    result.spfmPermille             = toPermille(total - singlePoint - residual, total);
    result.lfmPermille = toPermille(multipleDetected, multipleDetected + multipleLatent);
    result.pmhfFit     = static_cast<std::uint32_t>(singlePoint + residual + multipleLatent);

    metrics = result;
    return Result::Ok;
}

} // namespace

bool Metrics::isValid() const noexcept
{
    std::uint64_t const sum = static_cast<std::uint64_t>(safeFit) + singlePointFit + residualFit
                              + multiplePointDetectedFit + multiplePointLatentFit;
    return sum == totalFit;
}

void FmedaEngine::clear() noexcept
{
    for (std::size_t index = 0U; index < _elementCount; ++index)
    {
        _elements[index] = HardwareElement{};
    }
    _elementCount = 0U;
}

Result FmedaEngine::addElement(Id id, char const* name, std::uint32_t failureRateFit)
{
    if (findElement(id) != nullptr)
    {
        return Result::InvalidArgument;
    }
    if (_elementCount >= MAX_ELEMENTS)
    {
        return Result::Full;
    }

    HardwareElement element;
    element.id              = id;
    element.failureRateFit  = failureRateFit;
    Result const nameResult = copyName(element.name, name);
    if (nameResult != Result::Ok)
    {
        return nameResult;
    }

    _elements[_elementCount] = element;
    ++_elementCount;
    return Result::Ok;
}

Result FmedaEngine::removeElement(Id id)
{
    for (std::size_t index = 0U; index < _elementCount; ++index)
    {
        if (_elements[index].id == id)
        {
            for (std::size_t next = index + 1U; next < _elementCount; ++next)
            {
                _elements[next - 1U] = _elements[next];
            }
            --_elementCount;
            _elements[_elementCount] = HardwareElement{};
            return Result::Ok;
        }
    }
    return Result::NotFound;
}

HardwareElement const* FmedaEngine::getElement(Id id) const noexcept { return findElement(id); }

bool FmedaEngine::hasElement(Id id) const noexcept { return findElement(id) != nullptr; }

Result FmedaEngine::addFailureMode(Id elementId, FailureMode const& failureMode)
{
    HardwareElement* const element = findElement(elementId);
    if (element == nullptr)
    {
        return Result::NotFound;
    }
    if (!isValidClassification(failureMode.classification))
    {
        return Result::InvalidArgument;
    }
    if (findFailureMode(*element, failureMode.id) != nullptr)
    {
        return Result::InvalidArgument;
    }
    if (failureMode.safetyMechanismId.has_value()
        && (findSafetyMechanism(*element, failureMode.safetyMechanismId.value()) == nullptr))
    {
        return Result::NotFound;
    }
    if (element->failureModes.full())
    {
        return Result::Full;
    }

    element->failureModes.push_back(failureMode);
    return Result::Ok;
}

Result FmedaEngine::removeFailureMode(Id elementId, Id failureModeId)
{
    HardwareElement* const element = findElement(elementId);
    if (element == nullptr)
    {
        return Result::NotFound;
    }

    auto iterator = element->failureModes.begin();
    for (; iterator != element->failureModes.end(); ++iterator)
    {
        if (iterator->id == failureModeId)
        {
            break;
        }
    }
    if (iterator == element->failureModes.end())
    {
        return Result::NotFound;
    }

    element->failureModes.erase(iterator);
    return Result::Ok;
}

FailureMode const* FmedaEngine::getFailureMode(Id elementId, Id failureModeId) const noexcept
{
    HardwareElement const* const element = findElement(elementId);
    if (element == nullptr)
    {
        return nullptr;
    }
    return findFailureMode(*element, failureModeId);
}

Result FmedaEngine::addSafetyMechanism(Id elementId, SafetyMechanism const& safetyMechanism)
{
    HardwareElement* const element = findElement(elementId);
    if (element == nullptr)
    {
        return Result::NotFound;
    }
    if (safetyMechanism.coveragePercent > 100U)
    {
        return Result::InvalidArgument;
    }
    if (findSafetyMechanism(*element, safetyMechanism.id) != nullptr)
    {
        return Result::InvalidArgument;
    }
    if (element->safetyMechanisms.full())
    {
        return Result::Full;
    }

    element->safetyMechanisms.push_back(safetyMechanism);
    return Result::Ok;
}

Result FmedaEngine::removeSafetyMechanism(Id elementId, Id safetyMechanismId)
{
    HardwareElement* const element = findElement(elementId);
    if (element == nullptr)
    {
        return Result::NotFound;
    }

    auto iterator = element->safetyMechanisms.begin();
    for (; iterator != element->safetyMechanisms.end(); ++iterator)
    {
        if (iterator->id == safetyMechanismId)
        {
            break;
        }
    }
    if (iterator == element->safetyMechanisms.end())
    {
        return Result::NotFound;
    }

    element->safetyMechanisms.erase(iterator);

    for (FailureMode& failureMode : element->failureModes)
    {
        if (failureMode.safetyMechanismId.has_value()
            && (failureMode.safetyMechanismId.value() == safetyMechanismId))
        {
            failureMode.safetyMechanismId.reset();
        }
    }
    return Result::Ok;
}

SafetyMechanism const*
FmedaEngine::getSafetyMechanism(Id elementId, Id safetyMechanismId) const noexcept
{
    HardwareElement const* const element = findElement(elementId);
    if (element == nullptr)
    {
        return nullptr;
    }
    return findSafetyMechanism(*element, safetyMechanismId);
}

Result FmedaEngine::calculate(Id elementId, Metrics& metrics) const
{
    HardwareElement const* const element = findElement(elementId);
    if (element == nullptr)
    {
        return Result::NotFound;
    }
    return calculateElement(*element, metrics);
}

Result FmedaEngine::calculateAll(Metrics& metrics) const
{
    std::uint64_t total            = 0U;
    std::uint64_t safe             = 0U;
    std::uint64_t singlePoint      = 0U;
    std::uint64_t residual         = 0U;
    std::uint64_t multipleDetected = 0U;
    std::uint64_t multipleLatent   = 0U;

    for (std::size_t index = 0U; index < _elementCount; ++index)
    {
        Metrics elementMetrics;
        Result const result = calculateElement(_elements[index], elementMetrics);
        if (result != Result::Ok)
        {
            return result;
        }

        total += elementMetrics.totalFit;
        safe += elementMetrics.safeFit;
        singlePoint += elementMetrics.singlePointFit;
        residual += elementMetrics.residualFit;
        multipleDetected += elementMetrics.multiplePointDetectedFit;
        multipleLatent += elementMetrics.multiplePointLatentFit;
    }

    if (total > UINT32_MAX)
    {
        return Result::Overflow;
    }

    Metrics aggregate;
    aggregate.totalFit                 = static_cast<std::uint32_t>(total);
    aggregate.safeFit                  = static_cast<std::uint32_t>(safe);
    aggregate.singlePointFit           = static_cast<std::uint32_t>(singlePoint);
    aggregate.residualFit              = static_cast<std::uint32_t>(residual);
    aggregate.multiplePointDetectedFit = static_cast<std::uint32_t>(multipleDetected);
    aggregate.multiplePointLatentFit   = static_cast<std::uint32_t>(multipleLatent);
    aggregate.spfmPermille             = toPermille(total - singlePoint - residual, total);
    aggregate.lfmPermille = toPermille(multipleDetected, multipleDetected + multipleLatent);
    aggregate.pmhfFit     = static_cast<std::uint32_t>(singlePoint + residual + multipleLatent);

    metrics = aggregate;
    return Result::Ok;
}

HardwareElement* FmedaEngine::findElement(Id id) noexcept
{
    for (std::size_t index = 0U; index < _elementCount; ++index)
    {
        if (_elements[index].id == id)
        {
            return &_elements[index];
        }
    }
    return nullptr;
}

HardwareElement const* FmedaEngine::findElement(Id id) const noexcept
{
    for (std::size_t index = 0U; index < _elementCount; ++index)
    {
        if (_elements[index].id == id)
        {
            return &_elements[index];
        }
    }
    return nullptr;
}

} // namespace fmeda
