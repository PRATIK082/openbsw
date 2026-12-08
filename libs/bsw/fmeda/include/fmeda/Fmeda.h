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

#pragma once

#include <cstddef>
#include <cstdint>

#include <etl/optional.h>
#include <etl/string.h>
#include <etl/vector.h>

namespace fmeda
{

/// Maximum number of hardware elements managed by a FmedaEngine.
static constexpr std::size_t MAX_ELEMENTS = 8U;

/// Maximum number of failure modes of one hardware element.
static constexpr std::size_t MAX_FAILURE_MODES_PER_ELEMENT = 16U;

/// Maximum number of safety mechanisms of one hardware element.
static constexpr std::size_t MAX_MECHANISMS_PER_ELEMENT = 8U;

/// Capacity of the fixed-size names stored in the FMEDA model.
static constexpr std::size_t MAX_NAME_LENGTH = 32U;

/// Fixed-point scale of the ratio metrics: 1000 per-mille is 100%.
static constexpr std::uint16_t PERMILLE_100_PERCENT = 1000U;

/// Identifier of a hardware element, failure mode or safety mechanism.
///
/// Ids are unique among the elements of an engine and unique among the failure
/// modes, respectively the safety mechanisms, of one element.
using Id = std::uint32_t;

/// Classification of a failure mode for the ISO 26262-5 hardware metrics.
enum class FailureModeClass : std::uint8_t
{
    /// Failure does not violate the safety goal.
    Safe,
    /// Failure directly violates the safety goal and is not covered.
    SinglePoint,
    /// Dangerous failure that is not (fully) covered by a safety mechanism.
    Residual,
    /// Multiple-point failure detected by a safety mechanism.
    MultiplePointDetected,
    /// Multiple-point failure that stays latent, i.e. is not detected.
    MultiplePointLatent,
    /// Failure excluded from the analysis; it contributes to no metric.
    Excluded
};

/// Result of a FmedaEngine operation.
enum class Result : std::uint8_t
{
    Ok,
    /// Invalid parameter, e.g. a duplicate id, a bad coverage or a stale reference.
    InvalidArgument,
    /// Fixed capacity of the engine or of an element is exhausted.
    Full,
    /// Addressed element, failure mode or safety mechanism does not exist.
    NotFound,
    /// Accumulated failure rate does not fit into the metrics.
    Overflow
};

/// Safety mechanism (diagnostic) of a hardware element.
struct SafetyMechanism
{
    Id id{0U};
    etl::string<MAX_NAME_LENGTH> name{};
    /// Diagnostic coverage in percent (0..100).
    std::uint8_t coveragePercent{0U};
    /// true if the mechanism detects latent faults. A mechanism without latent
    /// detection cannot claim coverage over a MultiplePointLatent failure mode.
    bool isLatentDetection{false};
};

/// Failure mode of a hardware element.
struct FailureMode
{
    Id id{0U};
    etl::string<MAX_NAME_LENGTH> name{};
    /// Failure rate of the failure mode in FIT (failures per 10^9 hours).
    std::uint32_t failureRateFit{0U};
    FailureModeClass classification{FailureModeClass::Safe};
    /// Safety mechanism covering this failure mode, if any.
    etl::optional<Id> safetyMechanismId{};
};

/// Hardware element of the FMEDA model.
struct HardwareElement
{
    Id id{0U};
    etl::string<MAX_NAME_LENGTH> name{};
    /// Declared failure rate of the element in FIT. If non-zero it must equal the
    /// sum of the failure rates of the analysed (non-excluded) failure modes.
    std::uint32_t failureRateFit{0U};
    etl::vector<FailureMode, MAX_FAILURE_MODES_PER_ELEMENT> failureModes{};
    etl::vector<SafetyMechanism, MAX_MECHANISMS_PER_ELEMENT> safetyMechanisms{};
};

/// ISO 26262-5 hardware metrics of an element or of a set of elements.
///
/// All ratios are fixed-point per-mille values (1000 == 100%) to avoid floating
/// point. They are rounded half up. PMHF is expressed in FIT (failures per 10^9
/// hours); the value in failures per hour is pmhfFit / 10^9.
struct Metrics
{
    /// Sum of the failure rates of all analysed (non-excluded) failure modes, in FIT.
    std::uint32_t totalFit{0U};
    /// Sum of the failure rates of safe failure modes, in FIT.
    std::uint32_t safeFit{0U};
    /// Sum of the single-point failure rates, in FIT.
    std::uint32_t singlePointFit{0U};
    /// Sum of the residual failure rates, in FIT.
    std::uint32_t residualFit{0U};
    /// Sum of the detected multiple-point failure rates, in FIT.
    std::uint32_t multiplePointDetectedFit{0U};
    /// Sum of the latent multiple-point failure rates, in FIT.
    std::uint32_t multiplePointLatentFit{0U};
    /// Single-point fault metric, 1 - (singlePoint + residual) / total, per-mille.
    /// 1000 if totalFit is 0.
    std::uint16_t spfmPermille{PERMILLE_100_PERCENT};
    /// Latent fault metric, multiplePointDetected / (multiplePointDetected +
    /// multiplePointLatent), per-mille. 1000 if there is no multiple-point failure.
    std::uint16_t lfmPermille{PERMILLE_100_PERCENT};
    /// Probabilistic metric for random hardware failures, singlePoint + residual
    /// + multiplePointLatent, in FIT.
    std::uint32_t pmhfFit{0U};

    /// true if the failure rate buckets add up to totalFit.
    bool isValid() const noexcept;
};

} // namespace fmeda
