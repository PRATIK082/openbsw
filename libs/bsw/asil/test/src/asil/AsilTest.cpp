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

#include <asil/Asil.h>

namespace
{

using asil::Asil;

TEST(AsilTest, OrderingHelpers)
{
    EXPECT_TRUE(asil::isAtLeast(Asil::QM, Asil::QM));
    EXPECT_TRUE(asil::isAtLeast(Asil::A, Asil::QM));
    EXPECT_FALSE(asil::isAtLeast(Asil::QM, Asil::A));
    EXPECT_TRUE(asil::isAtLeast(Asil::D, Asil::C));
    EXPECT_FALSE(asil::isAtLeast(Asil::C, Asil::D));

    EXPECT_EQ(asil::maxAsil(Asil::B, Asil::D), Asil::D);
    EXPECT_EQ(asil::maxAsil(Asil::C, Asil::A), Asil::C);
    EXPECT_EQ(asil::maxAsil(Asil::QM, Asil::QM), Asil::QM);

    EXPECT_EQ(asil::minAsil(Asil::B, Asil::D), Asil::B);
    EXPECT_EQ(asil::minAsil(Asil::QM, Asil::A), Asil::QM);

    EXPECT_TRUE(asil::isSafetyAsil(Asil::A));
    EXPECT_TRUE(asil::isSafetyAsil(Asil::D));
    EXPECT_FALSE(asil::isSafetyAsil(Asil::QM));
}

TEST(AsilTest, ToString)
{
    EXPECT_STREQ(asil::toString(Asil::QM), "QM");
    EXPECT_STREQ(asil::toString(Asil::A), "A");
    EXPECT_STREQ(asil::toString(Asil::B), "B");
    EXPECT_STREQ(asil::toString(Asil::C), "C");
    EXPECT_STREQ(asil::toString(Asil::D), "D");
    EXPECT_STREQ(asil::toString(static_cast<Asil>(42U)), "INVALID");
}

TEST(AsilTest, SchemeTableContainsIso26262Schemes)
{
    struct ExpectedScheme
    {
        Asil parent;
        Asil first;
        Asil second;
    };

    ExpectedScheme const expected[] = {
        {Asil::D, Asil::C, Asil::A},
        {Asil::D, Asil::B, Asil::B},
        {Asil::D, Asil::D, Asil::QM},
        {Asil::C, Asil::B, Asil::A},
        {Asil::C, Asil::C, Asil::QM},
        {Asil::B, Asil::A, Asil::A},
        {Asil::B, Asil::B, Asil::QM},
        {Asil::A, Asil::A, Asil::QM},
    };

    EXPECT_EQ(sizeof(expected) / sizeof(expected[0]), asil::getSchemeCount());

    for (ExpectedScheme const& entry : expected)
    {
        asil::SchemeInfo const* const info = asil::findScheme(entry.first, entry.second);
        ASSERT_NE(info, nullptr);
        EXPECT_EQ(info->parent, entry.parent);
        EXPECT_NE(asil::findScheme(info->scheme), nullptr);
    }

    EXPECT_EQ(asil::findScheme(Asil::QM, Asil::QM), nullptr);
}

TEST(AsilTest, EveryStandardSchemeIsValid)
{
    ASSERT_EQ(asil::getSchemeCount(), asil::SCHEME_COUNT);

    for (std::size_t i = 0U; i < asil::getSchemeCount(); ++i)
    {
        asil::SchemeInfo const* const info = asil::getScheme(i);
        ASSERT_NE(info, nullptr);
        SCOPED_TRACE(asil::toString(info->scheme));

        EXPECT_TRUE(asil::canDecompose(info->parent, info->first, info->second));
        // The element order does not matter.
        EXPECT_TRUE(asil::canDecompose(info->parent, info->second, info->first));

        asil::DecompositionResult const result =
            asil::validateDecomposition(info->parent, info->first, info->second, true);
        EXPECT_TRUE(result.isOk());
        EXPECT_EQ(result.status, asil::Result::Ok);
        EXPECT_EQ(result.attainable, info->parent);
        EXPECT_EQ(asil::attainableAsil(info->first, info->second), info->parent);
    }

    EXPECT_EQ(asil::getScheme(asil::getSchemeCount()), nullptr);
}

TEST(AsilTest, InvalidSchemes)
{
    EXPECT_EQ(asil::findScheme(Asil::C, Asil::B), nullptr);
    EXPECT_EQ(asil::findScheme(Asil::D, Asil::A), nullptr);
    EXPECT_EQ(asil::findScheme(Asil::D, Asil::D), nullptr);
    EXPECT_EQ(asil::findScheme(Asil::QM, Asil::QM), nullptr);

    asil::DecompositionResult const result =
        asil::validateDecomposition(Asil::D, Asil::C, Asil::B, true);
    EXPECT_EQ(result.status, asil::Result::InvalidScheme);
    EXPECT_FALSE(result.isOk());
    EXPECT_EQ(result.attainable, Asil::C);

    EXPECT_FALSE(asil::canDecompose(Asil::D, Asil::C, Asil::B));
}

TEST(AsilTest, InsufficientAsil)
{
    asil::DecompositionResult result =
        asil::validateDecomposition(Asil::D, Asil::A, Asil::A, true);
    EXPECT_EQ(result.status, asil::Result::AsilInsufficient);
    EXPECT_EQ(result.attainable, Asil::B);

    result = asil::validateDecomposition(Asil::C, Asil::A, Asil::A, true);
    EXPECT_EQ(result.status, asil::Result::AsilInsufficient);
    EXPECT_EQ(result.attainable, Asil::B);

    result = asil::validateDecomposition(Asil::D, Asil::B, Asil::QM, true);
    EXPECT_EQ(result.status, asil::Result::AsilInsufficient);
    EXPECT_EQ(result.attainable, Asil::B);

    EXPECT_FALSE(asil::canDecompose(Asil::D, Asil::A, Asil::A));
}

TEST(AsilTest, MissingIndependence)
{
    asil::DecompositionResult const result =
        asil::validateDecomposition(Asil::D, Asil::C, Asil::A, false);
    EXPECT_EQ(result.status, asil::Result::MissingIndependence);
    EXPECT_EQ(result.attainable, Asil::D);
}

TEST(AsilTest, InsufficientAsilIsReportedBeforeIndependence)
{
    asil::DecompositionResult const result =
        asil::validateDecomposition(Asil::D, Asil::A, Asil::A, false);
    EXPECT_EQ(result.status, asil::Result::AsilInsufficient);
}

TEST(AsilTest, OverqualifiedSchemeIsAccepted)
{
    // B + B is the standard D decomposition; it attains more than C.
    asil::DecompositionResult const result =
        asil::validateDecomposition(Asil::C, Asil::B, Asil::B, true);
    EXPECT_EQ(result.status, asil::Result::Ok);
    EXPECT_EQ(result.attainable, Asil::D);
}

TEST(AsilTest, QmEdgeCases)
{
    EXPECT_EQ(asil::attainableAsil(Asil::QM, Asil::QM), Asil::QM);

    // A QM requirement cannot be decomposed.
    EXPECT_FALSE(asil::canDecompose(Asil::QM, Asil::A, Asil::QM));
    EXPECT_EQ(
        asil::validateDecomposition(Asil::QM, Asil::A, Asil::QM, true).status,
        asil::Result::InvalidScheme);
    EXPECT_EQ(
        asil::validateDecomposition(Asil::QM, Asil::QM, Asil::QM, true).status,
        asil::Result::InvalidScheme);

    // QM is a valid element ASIL in a decomposition.
    EXPECT_TRUE(asil::canDecompose(Asil::D, Asil::D, Asil::QM));
    EXPECT_TRUE(asil::validateDecomposition(Asil::D, Asil::D, Asil::QM, true).isOk());
    EXPECT_TRUE(asil::validateDecomposition(Asil::D, Asil::QM, Asil::D, true).isOk());
    EXPECT_TRUE(asil::validateDecomposition(Asil::A, Asil::QM, Asil::A, true).isOk());
    EXPECT_EQ(
        asil::validateDecomposition(Asil::D, Asil::QM, Asil::QM, true).status,
        asil::Result::InvalidScheme);
}

} // namespace
