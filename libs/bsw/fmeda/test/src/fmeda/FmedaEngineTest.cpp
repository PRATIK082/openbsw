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

#include <fmeda/FmedaEngine.h>

#include <cstdint>
#include <string>

#include <etl/optional.h>

namespace
{

using fmeda::FailureMode;
using fmeda::FailureModeClass;
using fmeda::FmedaEngine;
using fmeda::HardwareElement;
using fmeda::Id;
using fmeda::MAX_ELEMENTS;
using fmeda::MAX_FAILURE_MODES_PER_ELEMENT;
using fmeda::MAX_MECHANISMS_PER_ELEMENT;
using fmeda::Metrics;
using fmeda::Result;
using fmeda::SafetyMechanism;

FailureMode makeFailureMode(
    Id id,
    std::uint32_t failureRateFit,
    FailureModeClass classification,
    etl::optional<Id> safetyMechanismId = etl::nullopt)
{
    FailureMode failureMode;
    failureMode.id                = id;
    failureMode.failureRateFit    = failureRateFit;
    failureMode.classification    = classification;
    failureMode.safetyMechanismId = safetyMechanismId;
    return failureMode;
}

SafetyMechanism
makeSafetyMechanism(Id id, std::uint8_t coveragePercent, bool isLatentDetection = false)
{
    SafetyMechanism safetyMechanism;
    safetyMechanism.id                = id;
    safetyMechanism.coveragePercent   = coveragePercent;
    safetyMechanism.isLatentDetection = isLatentDetection;
    return safetyMechanism;
}

TEST(FmedaEngineTest, EmptyEngineMetrics)
{
    FmedaEngine engine;
    Metrics metrics;
    metrics.totalFit = 42U;

    EXPECT_EQ(engine.elementCount(), 0U);
    EXPECT_EQ(engine.calculateAll(metrics), Result::Ok);
    EXPECT_EQ(metrics.totalFit, 0U);
    EXPECT_EQ(metrics.safeFit, 0U);
    EXPECT_EQ(metrics.singlePointFit, 0U);
    EXPECT_EQ(metrics.residualFit, 0U);
    EXPECT_EQ(metrics.multiplePointDetectedFit, 0U);
    EXPECT_EQ(metrics.multiplePointLatentFit, 0U);
    EXPECT_EQ(metrics.spfmPermille, 1000U);
    EXPECT_EQ(metrics.lfmPermille, 1000U);
    EXPECT_EQ(metrics.pmhfFit, 0U);
    EXPECT_TRUE(metrics.isValid());
}

TEST(FmedaEngineTest, AddGetRemoveElement)
{
    FmedaEngine engine;

    ASSERT_EQ(engine.addElement(7U, "MCU", 1000U), Result::Ok);
    EXPECT_EQ(engine.elementCount(), 1U);
    EXPECT_TRUE(engine.hasElement(7U));
    EXPECT_FALSE(engine.hasElement(8U));

    HardwareElement const* const element = engine.getElement(7U);
    ASSERT_NE(element, nullptr);
    EXPECT_EQ(element->id, 7U);
    EXPECT_STREQ(element->name.c_str(), "MCU");
    EXPECT_EQ(element->failureRateFit, 1000U);
    EXPECT_TRUE(element->failureModes.empty());
    EXPECT_TRUE(element->safetyMechanisms.empty());

    EXPECT_EQ(engine.getElement(8U), nullptr);

    EXPECT_EQ(engine.removeElement(7U), Result::Ok);
    EXPECT_EQ(engine.elementCount(), 0U);
    EXPECT_FALSE(engine.hasElement(7U));
    EXPECT_EQ(engine.removeElement(7U), Result::NotFound);
}

TEST(FmedaEngineTest, DuplicateElementId)
{
    FmedaEngine engine;

    ASSERT_EQ(engine.addElement(1U), Result::Ok);
    EXPECT_EQ(engine.addElement(1U), Result::InvalidArgument);
    EXPECT_EQ(engine.elementCount(), 1U);
}

TEST(FmedaEngineTest, ElementCapacity)
{
    FmedaEngine engine;

    for (std::size_t index = 0U; index < MAX_ELEMENTS; ++index)
    {
        ASSERT_EQ(engine.addElement(static_cast<Id>(index + 1U)), Result::Ok);
    }
    EXPECT_EQ(engine.elementCount(), MAX_ELEMENTS);
    EXPECT_EQ(engine.addElement(MAX_ELEMENTS + 1U), Result::Full);

    ASSERT_EQ(engine.removeElement(1U), Result::Ok);
    EXPECT_EQ(engine.addElement(100U), Result::Ok);
    EXPECT_TRUE(engine.hasElement(100U));
}

TEST(FmedaEngineTest, ElementNameHandling)
{
    FmedaEngine engine;

    EXPECT_EQ(engine.addElement(1U, nullptr), Result::Ok);
    EXPECT_STREQ(engine.getElement(1U)->name.c_str(), "");

    std::string const longest(fmeda::MAX_NAME_LENGTH, 'a');
    EXPECT_EQ(engine.addElement(2U, longest.c_str()), Result::Ok);
    EXPECT_EQ(engine.getElement(2U)->name.size(), fmeda::MAX_NAME_LENGTH);

    std::string const tooLong(fmeda::MAX_NAME_LENGTH + 1U, 'b');
    EXPECT_EQ(engine.addElement(3U, tooLong.c_str()), Result::InvalidArgument);
    EXPECT_FALSE(engine.hasElement(3U));
}

TEST(FmedaEngineTest, AddGetRemoveFailureMode)
{
    FmedaEngine engine;
    ASSERT_EQ(engine.addElement(1U), Result::Ok);

    EXPECT_EQ(
        engine.addFailureMode(1U, makeFailureMode(10U, 100U, FailureModeClass::Safe)), Result::Ok);

    FailureMode const* const failureMode = engine.getFailureMode(1U, 10U);
    ASSERT_NE(failureMode, nullptr);
    EXPECT_EQ(failureMode->id, 10U);
    EXPECT_EQ(failureMode->failureRateFit, 100U);
    EXPECT_EQ(failureMode->classification, FailureModeClass::Safe);
    EXPECT_FALSE(failureMode->safetyMechanismId.has_value());

    EXPECT_EQ(engine.getFailureMode(1U, 11U), nullptr);
    EXPECT_EQ(engine.getFailureMode(2U, 10U), nullptr);

    EXPECT_EQ(engine.removeFailureMode(1U, 10U), Result::Ok);
    EXPECT_EQ(engine.getFailureMode(1U, 10U), nullptr);
    EXPECT_EQ(engine.removeFailureMode(1U, 10U), Result::NotFound);
    EXPECT_EQ(engine.removeFailureMode(2U, 10U), Result::NotFound);
}

TEST(FmedaEngineTest, FailureModeCapacity)
{
    FmedaEngine engine;
    ASSERT_EQ(engine.addElement(1U), Result::Ok);

    for (std::size_t index = 0U; index < MAX_FAILURE_MODES_PER_ELEMENT; ++index)
    {
        ASSERT_EQ(
            engine.addFailureMode(
                1U, makeFailureMode(static_cast<Id>(index), 1U, FailureModeClass::Safe)),
            Result::Ok);
    }
    EXPECT_EQ(
        engine.addFailureMode(1U, makeFailureMode(99U, 1U, FailureModeClass::Safe)), Result::Full);

    ASSERT_EQ(engine.removeFailureMode(1U, 0U), Result::Ok);
    EXPECT_EQ(
        engine.addFailureMode(1U, makeFailureMode(99U, 1U, FailureModeClass::Safe)), Result::Ok);
}

TEST(FmedaEngineTest, DuplicateFailureModeId)
{
    FmedaEngine engine;
    ASSERT_EQ(engine.addElement(1U), Result::Ok);
    ASSERT_EQ(engine.addElement(2U), Result::Ok);

    EXPECT_EQ(
        engine.addFailureMode(1U, makeFailureMode(5U, 1U, FailureModeClass::Safe)), Result::Ok);
    EXPECT_EQ(
        engine.addFailureMode(1U, makeFailureMode(5U, 2U, FailureModeClass::Safe)),
        Result::InvalidArgument);
    // Failure mode ids are scoped to one element.
    EXPECT_EQ(
        engine.addFailureMode(2U, makeFailureMode(5U, 3U, FailureModeClass::Safe)), Result::Ok);
}

TEST(FmedaEngineTest, AddGetRemoveSafetyMechanism)
{
    FmedaEngine engine;
    ASSERT_EQ(engine.addElement(1U), Result::Ok);

    EXPECT_EQ(engine.addSafetyMechanism(1U, makeSafetyMechanism(20U, 90U, true)), Result::Ok);

    SafetyMechanism const* const safetyMechanism = engine.getSafetyMechanism(1U, 20U);
    ASSERT_NE(safetyMechanism, nullptr);
    EXPECT_EQ(safetyMechanism->id, 20U);
    EXPECT_EQ(safetyMechanism->coveragePercent, 90U);
    EXPECT_TRUE(safetyMechanism->isLatentDetection);

    EXPECT_EQ(engine.getSafetyMechanism(1U, 21U), nullptr);
    EXPECT_EQ(engine.getSafetyMechanism(2U, 20U), nullptr);

    EXPECT_EQ(engine.removeSafetyMechanism(1U, 20U), Result::Ok);
    EXPECT_EQ(engine.getSafetyMechanism(1U, 20U), nullptr);
    EXPECT_EQ(engine.removeSafetyMechanism(1U, 20U), Result::NotFound);
    EXPECT_EQ(engine.removeSafetyMechanism(2U, 20U), Result::NotFound);
}

TEST(FmedaEngineTest, SafetyMechanismCapacity)
{
    FmedaEngine engine;
    ASSERT_EQ(engine.addElement(1U), Result::Ok);

    for (std::size_t index = 0U; index < MAX_MECHANISMS_PER_ELEMENT; ++index)
    {
        ASSERT_EQ(
            engine.addSafetyMechanism(1U, makeSafetyMechanism(static_cast<Id>(index), 50U)),
            Result::Ok);
    }
    EXPECT_EQ(engine.addSafetyMechanism(1U, makeSafetyMechanism(99U, 50U)), Result::Full);

    ASSERT_EQ(engine.removeSafetyMechanism(1U, 0U), Result::Ok);
    EXPECT_EQ(engine.addSafetyMechanism(1U, makeSafetyMechanism(99U, 50U)), Result::Ok);
}

TEST(FmedaEngineTest, InvalidCoverage)
{
    FmedaEngine engine;
    ASSERT_EQ(engine.addElement(1U), Result::Ok);

    EXPECT_EQ(
        engine.addSafetyMechanism(1U, makeSafetyMechanism(1U, 101U)), Result::InvalidArgument);
    EXPECT_EQ(engine.addSafetyMechanism(1U, makeSafetyMechanism(1U, 100U)), Result::Ok);
    EXPECT_EQ(engine.addSafetyMechanism(1U, makeSafetyMechanism(1U, 0U)), Result::InvalidArgument);
}

TEST(FmedaEngineTest, DuplicateSafetyMechanismId)
{
    FmedaEngine engine;
    ASSERT_EQ(engine.addElement(1U), Result::Ok);

    ASSERT_EQ(engine.addSafetyMechanism(1U, makeSafetyMechanism(1U, 10U)), Result::Ok);
    EXPECT_EQ(engine.addSafetyMechanism(1U, makeSafetyMechanism(1U, 20U)), Result::InvalidArgument);
}

TEST(FmedaEngineTest, InvalidClassification)
{
    FmedaEngine engine;
    ASSERT_EQ(engine.addElement(1U), Result::Ok);

    EXPECT_EQ(
        engine.addFailureMode(1U, makeFailureMode(1U, 10U, static_cast<FailureModeClass>(42U))),
        Result::InvalidArgument);
    EXPECT_EQ(engine.getFailureMode(1U, 1U), nullptr);
}

TEST(FmedaEngineTest, UnknownMechanismReference)
{
    FmedaEngine engine;
    ASSERT_EQ(engine.addElement(1U), Result::Ok);

    EXPECT_EQ(
        engine.addFailureMode(
            1U, makeFailureMode(1U, 10U, FailureModeClass::Residual, etl::optional<Id>(5U))),
        Result::NotFound);

    ASSERT_EQ(engine.addSafetyMechanism(1U, makeSafetyMechanism(5U, 50U)), Result::Ok);
    EXPECT_EQ(
        engine.addFailureMode(
            1U, makeFailureMode(1U, 10U, FailureModeClass::Residual, etl::optional<Id>(5U))),
        Result::Ok);
}

TEST(FmedaEngineTest, HandComputedMetrics)
{
    FmedaEngine engine;
    ASSERT_EQ(engine.addElement(1U, "MCU", 800U), Result::Ok);
    ASSERT_EQ(engine.addSafetyMechanism(1U, makeSafetyMechanism(1U, 60U)), Result::Ok);
    ASSERT_EQ(engine.addSafetyMechanism(1U, makeSafetyMechanism(2U, 80U, true)), Result::Ok);

    ASSERT_EQ(
        engine.addFailureMode(1U, makeFailureMode(10U, 100U, FailureModeClass::Safe)), Result::Ok);
    ASSERT_EQ(
        engine.addFailureMode(1U, makeFailureMode(11U, 200U, FailureModeClass::SinglePoint)),
        Result::Ok);
    ASSERT_EQ(
        engine.addFailureMode(
            1U, makeFailureMode(12U, 300U, FailureModeClass::Residual, etl::optional<Id>(1U))),
        Result::Ok);
    ASSERT_EQ(
        engine.addFailureMode(
            1U, makeFailureMode(13U, 50U, FailureModeClass::MultiplePointDetected)),
        Result::Ok);
    ASSERT_EQ(
        engine.addFailureMode(
            1U,
            makeFailureMode(
                14U, 150U, FailureModeClass::MultiplePointLatent, etl::optional<Id>(2U))),
        Result::Ok);

    Metrics metrics;
    ASSERT_EQ(engine.calculate(1U, metrics), Result::Ok);

    // 300 FIT at 60% coverage: 180 FIT detected, 120 FIT residual.
    // 150 FIT at 80% latent coverage: 120 FIT detected, 30 FIT latent.
    EXPECT_EQ(metrics.totalFit, 800U);
    EXPECT_EQ(metrics.safeFit, 100U);
    EXPECT_EQ(metrics.singlePointFit, 200U);
    EXPECT_EQ(metrics.residualFit, 120U);
    EXPECT_EQ(metrics.multiplePointDetectedFit, 350U);
    EXPECT_EQ(metrics.multiplePointLatentFit, 30U);
    // SPFM = 1 - (200 + 120) / 800 = 1 - 320 / 800 = 0.6
    EXPECT_EQ(metrics.spfmPermille, 600U);
    // LFM = 1 - 30 / (350 + 30) = 350 / 380 = 0.92105...
    EXPECT_EQ(metrics.lfmPermille, 921U);
    // PMHF = 200 + 120 + 30
    EXPECT_EQ(metrics.pmhfFit, 350U);
    EXPECT_TRUE(metrics.isValid());
}

TEST(FmedaEngineTest, AllSafeElement)
{
    FmedaEngine engine;
    ASSERT_EQ(engine.addElement(1U, "sensor", 500U), Result::Ok);
    ASSERT_EQ(
        engine.addFailureMode(1U, makeFailureMode(1U, 100U, FailureModeClass::Safe)), Result::Ok);
    ASSERT_EQ(
        engine.addFailureMode(1U, makeFailureMode(2U, 400U, FailureModeClass::Safe)), Result::Ok);

    Metrics metrics;
    ASSERT_EQ(engine.calculate(1U, metrics), Result::Ok);
    EXPECT_EQ(metrics.totalFit, 500U);
    EXPECT_EQ(metrics.safeFit, 500U);
    EXPECT_EQ(metrics.spfmPermille, 1000U);
    EXPECT_EQ(metrics.lfmPermille, 1000U);
    EXPECT_EQ(metrics.pmhfFit, 0U);
    EXPECT_TRUE(metrics.isValid());
}

TEST(FmedaEngineTest, ZeroFailureRate)
{
    FmedaEngine engine;
    ASSERT_EQ(engine.addElement(1U), Result::Ok);
    ASSERT_EQ(
        engine.addFailureMode(1U, makeFailureMode(1U, 0U, FailureModeClass::SinglePoint)),
        Result::Ok);

    Metrics metrics;
    ASSERT_EQ(engine.calculate(1U, metrics), Result::Ok);
    EXPECT_EQ(metrics.totalFit, 0U);
    EXPECT_EQ(metrics.singlePointFit, 0U);
    EXPECT_EQ(metrics.spfmPermille, 1000U);
    EXPECT_EQ(metrics.lfmPermille, 1000U);
    EXPECT_EQ(metrics.pmhfFit, 0U);
    EXPECT_TRUE(metrics.isValid());
}

TEST(FmedaEngineTest, ExcludedFailureModes)
{
    FmedaEngine engine;
    ASSERT_EQ(engine.addElement(1U, "connector", 100U), Result::Ok);
    ASSERT_EQ(
        engine.addFailureMode(1U, makeFailureMode(1U, 500U, FailureModeClass::Excluded)),
        Result::Ok);
    ASSERT_EQ(
        engine.addFailureMode(1U, makeFailureMode(2U, 100U, FailureModeClass::Safe)), Result::Ok);

    Metrics metrics;
    ASSERT_EQ(engine.calculate(1U, metrics), Result::Ok);
    EXPECT_EQ(metrics.totalFit, 100U);
    EXPECT_EQ(metrics.safeFit, 100U);
    EXPECT_EQ(metrics.spfmPermille, 1000U);
    EXPECT_TRUE(metrics.isValid());
}

TEST(FmedaEngineTest, LatentContribution)
{
    FmedaEngine engine;
    ASSERT_EQ(engine.addElement(1U, "power supply", 150U), Result::Ok);
    ASSERT_EQ(
        engine.addFailureMode(1U, makeFailureMode(1U, 150U, FailureModeClass::MultiplePointLatent)),
        Result::Ok);

    Metrics metrics;
    ASSERT_EQ(engine.calculate(1U, metrics), Result::Ok);
    EXPECT_EQ(metrics.totalFit, 150U);
    EXPECT_EQ(metrics.multiplePointDetectedFit, 0U);
    EXPECT_EQ(metrics.multiplePointLatentFit, 150U);
    EXPECT_EQ(metrics.spfmPermille, 1000U);
    EXPECT_EQ(metrics.lfmPermille, 0U);
    EXPECT_EQ(metrics.pmhfFit, 150U);
    EXPECT_TRUE(metrics.isValid());
}

TEST(FmedaEngineTest, LatentDetectionMechanismRequired)
{
    FmedaEngine engine;
    ASSERT_EQ(engine.addElement(1U), Result::Ok);
    ASSERT_EQ(engine.addElement(2U), Result::Ok);

    // A non-latent mechanism cannot cover a latent failure mode.
    ASSERT_EQ(engine.addSafetyMechanism(1U, makeSafetyMechanism(1U, 80U, false)), Result::Ok);
    ASSERT_EQ(
        engine.addFailureMode(
            1U,
            makeFailureMode(
                1U, 150U, FailureModeClass::MultiplePointLatent, etl::optional<Id>(1U))),
        Result::Ok);

    Metrics metrics;
    ASSERT_EQ(engine.calculate(1U, metrics), Result::Ok);
    EXPECT_EQ(metrics.multiplePointDetectedFit, 0U);
    EXPECT_EQ(metrics.multiplePointLatentFit, 150U);
    EXPECT_EQ(metrics.lfmPermille, 0U);
    EXPECT_EQ(metrics.pmhfFit, 150U);

    // A latent detection mechanism covers 80% of the latent failure mode.
    ASSERT_EQ(engine.addSafetyMechanism(2U, makeSafetyMechanism(1U, 80U, true)), Result::Ok);
    ASSERT_EQ(
        engine.addFailureMode(
            2U,
            makeFailureMode(
                1U, 150U, FailureModeClass::MultiplePointLatent, etl::optional<Id>(1U))),
        Result::Ok);

    ASSERT_EQ(engine.calculate(2U, metrics), Result::Ok);
    EXPECT_EQ(metrics.multiplePointDetectedFit, 120U);
    EXPECT_EQ(metrics.multiplePointLatentFit, 30U);
    EXPECT_EQ(metrics.lfmPermille, 800U);
    EXPECT_EQ(metrics.pmhfFit, 30U);
}

TEST(FmedaEngineTest, CoverageRounding)
{
    FmedaEngine engine;
    ASSERT_EQ(engine.addElement(1U, "driver", 333U), Result::Ok);
    ASSERT_EQ(engine.addSafetyMechanism(1U, makeSafetyMechanism(1U, 50U)), Result::Ok);
    ASSERT_EQ(
        engine.addFailureMode(
            1U, makeFailureMode(1U, 333U, FailureModeClass::Residual, etl::optional<Id>(1U))),
        Result::Ok);

    Metrics metrics;
    ASSERT_EQ(engine.calculate(1U, metrics), Result::Ok);
    // 333 * 50% = 166.5, rounded half up to 167.
    EXPECT_EQ(metrics.multiplePointDetectedFit, 167U);
    EXPECT_EQ(metrics.residualFit, 166U);
    // SPFM = 1 - 166 / 333, rounded half up.
    EXPECT_EQ(metrics.spfmPermille, 502U);
    EXPECT_EQ(metrics.lfmPermille, 1000U);
    EXPECT_EQ(metrics.pmhfFit, 166U);
    EXPECT_TRUE(metrics.isValid());
}

TEST(FmedaEngineTest, SinglePointCoverage)
{
    FmedaEngine engine;
    ASSERT_EQ(engine.addElement(1U, "actuator", 200U), Result::Ok);
    ASSERT_EQ(engine.addSafetyMechanism(1U, makeSafetyMechanism(1U, 25U)), Result::Ok);
    ASSERT_EQ(
        engine.addFailureMode(
            1U, makeFailureMode(1U, 200U, FailureModeClass::SinglePoint, etl::optional<Id>(1U))),
        Result::Ok);

    Metrics metrics;
    ASSERT_EQ(engine.calculate(1U, metrics), Result::Ok);
    EXPECT_EQ(metrics.multiplePointDetectedFit, 50U);
    EXPECT_EQ(metrics.singlePointFit, 150U);
    EXPECT_EQ(metrics.spfmPermille, 250U);
    EXPECT_EQ(metrics.pmhfFit, 150U);
    EXPECT_TRUE(metrics.isValid());
}

TEST(FmedaEngineTest, RemovalAndRecomputation)
{
    FmedaEngine engine;
    ASSERT_EQ(engine.addElement(1U), Result::Ok);
    ASSERT_EQ(engine.addSafetyMechanism(1U, makeSafetyMechanism(1U, 100U)), Result::Ok);
    ASSERT_EQ(
        engine.addFailureMode(1U, makeFailureMode(1U, 100U, FailureModeClass::Safe)), Result::Ok);
    ASSERT_EQ(
        engine.addFailureMode(1U, makeFailureMode(2U, 100U, FailureModeClass::SinglePoint)),
        Result::Ok);
    ASSERT_EQ(
        engine.addFailureMode(
            1U, makeFailureMode(3U, 100U, FailureModeClass::Residual, etl::optional<Id>(1U))),
        Result::Ok);

    Metrics metrics;
    ASSERT_EQ(engine.calculate(1U, metrics), Result::Ok);
    EXPECT_EQ(metrics.totalFit, 300U);
    EXPECT_EQ(metrics.multiplePointDetectedFit, 100U);
    EXPECT_EQ(metrics.residualFit, 0U);
    EXPECT_EQ(metrics.spfmPermille, 667U);
    EXPECT_EQ(metrics.pmhfFit, 100U);

    ASSERT_EQ(engine.removeFailureMode(1U, 3U), Result::Ok);
    ASSERT_EQ(engine.calculate(1U, metrics), Result::Ok);
    EXPECT_EQ(metrics.totalFit, 200U);
    EXPECT_EQ(metrics.multiplePointDetectedFit, 0U);
    EXPECT_EQ(metrics.spfmPermille, 500U);
    EXPECT_EQ(metrics.pmhfFit, 100U);

    ASSERT_EQ(engine.removeFailureMode(1U, 1U), Result::Ok);
    ASSERT_EQ(engine.calculate(1U, metrics), Result::Ok);
    EXPECT_EQ(metrics.totalFit, 100U);
    EXPECT_EQ(metrics.spfmPermille, 0U);
    EXPECT_EQ(metrics.pmhfFit, 100U);

    // Removing the mechanism turns the covered failure mode into a residual one.
    ASSERT_EQ(
        engine.addFailureMode(
            1U, makeFailureMode(4U, 100U, FailureModeClass::Residual, etl::optional<Id>(1U))),
        Result::Ok);
    ASSERT_EQ(engine.calculate(1U, metrics), Result::Ok);
    EXPECT_EQ(metrics.multiplePointDetectedFit, 100U);
    EXPECT_EQ(metrics.residualFit, 0U);

    ASSERT_EQ(engine.removeSafetyMechanism(1U, 1U), Result::Ok);
    FailureMode const* const failureMode = engine.getFailureMode(1U, 4U);
    ASSERT_NE(failureMode, nullptr);
    EXPECT_FALSE(failureMode->safetyMechanismId.has_value());

    ASSERT_EQ(engine.calculate(1U, metrics), Result::Ok);
    EXPECT_EQ(metrics.multiplePointDetectedFit, 0U);
    EXPECT_EQ(metrics.residualFit, 100U);
    EXPECT_EQ(metrics.spfmPermille, 0U);
    EXPECT_EQ(metrics.pmhfFit, 200U);
}

TEST(FmedaEngineTest, AggregateOverElements)
{
    FmedaEngine engine;
    ASSERT_EQ(engine.addElement(1U, "first", 200U), Result::Ok);
    ASSERT_EQ(
        engine.addFailureMode(1U, makeFailureMode(1U, 100U, FailureModeClass::Safe)), Result::Ok);
    ASSERT_EQ(
        engine.addFailureMode(1U, makeFailureMode(2U, 100U, FailureModeClass::SinglePoint)),
        Result::Ok);

    ASSERT_EQ(engine.addElement(2U, "second", 300U), Result::Ok);
    ASSERT_EQ(engine.addSafetyMechanism(2U, makeSafetyMechanism(1U, 50U)), Result::Ok);
    ASSERT_EQ(
        engine.addFailureMode(
            2U, makeFailureMode(1U, 300U, FailureModeClass::Residual, etl::optional<Id>(1U))),
        Result::Ok);

    Metrics metrics;
    ASSERT_EQ(engine.calculateAll(metrics), Result::Ok);
    EXPECT_EQ(metrics.totalFit, 500U);
    EXPECT_EQ(metrics.safeFit, 100U);
    EXPECT_EQ(metrics.singlePointFit, 100U);
    EXPECT_EQ(metrics.residualFit, 150U);
    EXPECT_EQ(metrics.multiplePointDetectedFit, 150U);
    EXPECT_EQ(metrics.multiplePointLatentFit, 0U);
    EXPECT_EQ(metrics.spfmPermille, 500U);
    EXPECT_EQ(metrics.lfmPermille, 1000U);
    EXPECT_EQ(metrics.pmhfFit, 250U);
    EXPECT_TRUE(metrics.isValid());
}

TEST(FmedaEngineTest, DeclaredElementRateMismatch)
{
    FmedaEngine engine;
    ASSERT_EQ(engine.addElement(1U, "mismatch", 100U), Result::Ok);
    ASSERT_EQ(
        engine.addFailureMode(1U, makeFailureMode(1U, 50U, FailureModeClass::Safe)), Result::Ok);

    Metrics metrics;
    metrics.totalFit = 12345U;
    EXPECT_EQ(engine.calculate(1U, metrics), Result::InvalidArgument);
    // The metrics are only written on success.
    EXPECT_EQ(metrics.totalFit, 12345U);

    EXPECT_EQ(engine.calculateAll(metrics), Result::InvalidArgument);
}

TEST(FmedaEngineTest, FailureRateOverflow)
{
    FmedaEngine engine;
    ASSERT_EQ(engine.addElement(1U), Result::Ok);
    ASSERT_EQ(
        engine.addFailureMode(1U, makeFailureMode(1U, 0xFFFFFFFFU, FailureModeClass::Safe)),
        Result::Ok);
    ASSERT_EQ(
        engine.addFailureMode(1U, makeFailureMode(2U, 1U, FailureModeClass::Safe)), Result::Ok);

    Metrics metrics;
    EXPECT_EQ(engine.calculate(1U, metrics), Result::Overflow);
    EXPECT_EQ(engine.calculateAll(metrics), Result::Overflow);
}

TEST(FmedaEngineTest, CalculateUnknownElement)
{
    FmedaEngine engine;

    Metrics metrics;
    EXPECT_EQ(engine.calculate(1U, metrics), Result::NotFound);
}

TEST(FmedaEngineTest, ClearEngine)
{
    FmedaEngine engine;
    ASSERT_EQ(engine.addElement(1U), Result::Ok);
    ASSERT_EQ(
        engine.addFailureMode(1U, makeFailureMode(1U, 100U, FailureModeClass::Safe)), Result::Ok);

    engine.clear();

    EXPECT_EQ(engine.elementCount(), 0U);
    EXPECT_FALSE(engine.hasElement(1U));
    EXPECT_EQ(engine.getElement(1U), nullptr);

    Metrics metrics;
    EXPECT_EQ(engine.calculateAll(metrics), Result::Ok);
    EXPECT_EQ(metrics.totalFit, 0U);
    EXPECT_EQ(metrics.spfmPermille, 1000U);
}

} // namespace
