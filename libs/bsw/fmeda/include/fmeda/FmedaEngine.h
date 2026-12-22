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
 * \req SYS-MW-010 FMEDA hardware safety metrics engine.
 * \trace TEST: FmedaEngineTest (libs/bsw/fmeda/test)
 */

#pragma once

#include <fmeda/Fmeda.h>

#include <cstddef>
#include <cstdint>

#include <etl/array.h>

namespace fmeda
{

/**
 * Bounded FMEDA engine for ISO 26262-5 hardware safety metrics.
 *
 * The engine holds up to MAX_ELEMENTS hardware elements. Each element holds up
 * to MAX_FAILURE_MODES_PER_ELEMENT failure modes and MAX_MECHANISMS_PER_ELEMENT
 * safety mechanisms. All storage is statically allocated through ETL
 * containers; there is no heap allocation and no exception is thrown.
 *
 * The failure rate of a dangerous failure mode is split by the coverage of the
 * safety mechanism referenced by the failure mode:
 * - the covered part is counted as MultiplePointDetected,
 * - the uncovered part is counted according to the declared classification
 *   (SinglePoint, Residual, MultiplePointDetected or MultiplePointLatent).
 *
 * A MultiplePointLatent failure mode is only covered by a mechanism with
 * isLatentDetection set. Safe failure modes are never split, and Excluded
 * failure modes are ignored completely.
 */
class FmedaEngine
{
public:
    FmedaEngine() = default;

    /// Remove all elements.
    void clear() noexcept;

    /// Add a hardware element with \p id.
    ///
    /// \param id             Unique element id.
    /// \param name           Name, at most MAX_NAME_LENGTH characters.
    /// \param failureRateFit Declared element failure rate in FIT, or 0 if it is
    ///                       not checked against the failure modes.
    /// \return Ok, InvalidArgument (duplicate id or name too long) or Full.
    Result addElement(Id id, char const* name = "", std::uint32_t failureRateFit = 0U);

    /// Remove the element with \p id and all its failure modes and mechanisms.
    /// \return Ok or NotFound.
    Result removeElement(Id id);

    /// Element with \p id, or nullptr.
    HardwareElement const* getElement(Id id) const noexcept;

    /// true if an element with \p id exists.
    bool hasElement(Id id) const noexcept;

    /// Number of registered elements.
    std::size_t elementCount() const noexcept { return _elementCount; }

    /// Add a failure mode to an element.
    ///
    /// The referenced safety mechanism must already exist on the element.
    /// \return Ok, NotFound (element or referenced mechanism missing),
    ///         InvalidArgument (duplicate failure mode id or invalid
    ///         classification) or Full.
    Result addFailureMode(Id elementId, FailureMode const& failureMode);

    /// Remove a failure mode from an element.
    /// \return Ok or NotFound.
    Result removeFailureMode(Id elementId, Id failureModeId);

    /// Failure mode with \p failureModeId on the element, or nullptr.
    FailureMode const* getFailureMode(Id elementId, Id failureModeId) const noexcept;

    /// Add a safety mechanism to an element.
    ///
    /// \return Ok, NotFound, InvalidArgument (duplicate id or coverage above
    ///         100 percent) or Full.
    Result addSafetyMechanism(Id elementId, SafetyMechanism const& safetyMechanism);

    /// Remove a safety mechanism from an element.
    ///
    /// Failure modes referencing the removed mechanism lose their reference.
    /// \return Ok or NotFound.
    Result removeSafetyMechanism(Id elementId, Id safetyMechanismId);

    /// Safety mechanism with \p safetyMechanismId on the element, or nullptr.
    SafetyMechanism const* getSafetyMechanism(Id elementId, Id safetyMechanismId) const noexcept;

    /// Compute the ISO 26262-5 hardware metrics of one element.
    ///
    /// The failure rates are accumulated without overflow and the result is
    /// written to \p metrics only on success.
    /// \return Ok, NotFound, Overflow or InvalidArgument (stale mechanism
    ///         reference or declared element failure rate mismatch).
    Result calculate(Id elementId, Metrics& metrics) const;

    /// Compute the ISO 26262-5 hardware metrics aggregated over all elements.
    ///
    /// With no element the metrics are zero and the ratios are 100 percent.
    /// \return Ok, Overflow or InvalidArgument.
    Result calculateAll(Metrics& metrics) const;

private:
    HardwareElement* findElement(Id id) noexcept;
    HardwareElement const* findElement(Id id) const noexcept;

    etl::array<HardwareElement, MAX_ELEMENTS> _elements{};
    std::size_t _elementCount{0U};
};

} // namespace fmeda
