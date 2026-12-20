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

#include <wdgm/WdgM.h>

namespace
{

wdgm::EntityConfig makeEntity(uint32_t id, uint32_t aliveMin = 1U, uint32_t aliveMax = 1U, bool qa = false)
{
    wdgm::EntityConfig c{};
    c.id        = id;
    c.aliveMin  = aliveMin;
    c.aliveMax  = aliveMax;
    c.qaEnabled = qa;
    return c;
}

} // namespace

TEST(WdgMTest, AlivePass)
{
    auto& w = wdgm::WdgM::instance();
    wdgm::EntityConfig cfgs[1U] = {makeEntity(1U)};
    ASSERT_TRUE(w.init(cfgs, 1U));
    int cbCount = 0;
    w.setSafeStateCallback([&]() { ++cbCount; });
    w.checkpointReached(1U);
    w.mainFunction();
    EXPECT_EQ(cbCount, 0);
    EXPECT_FALSE(w.hasFailure());
    EXPECT_FALSE(w.isEntityFailed(1U));
}

TEST(WdgMTest, AliveFailTooFew)
{
    auto& w = wdgm::WdgM::instance();
    wdgm::EntityConfig cfgs[1U] = {makeEntity(1U)};
    ASSERT_TRUE(w.init(cfgs, 1U));
    int cbCount = 0;
    w.setSafeStateCallback([&]() { ++cbCount; });
    w.mainFunction();
    EXPECT_EQ(cbCount, 1);
    EXPECT_TRUE(w.hasFailure());
    EXPECT_TRUE(w.isEntityFailed(1U));
}

TEST(WdgMTest, AliveFailTooMany)
{
    auto& w = wdgm::WdgM::instance();
    wdgm::EntityConfig cfgs[1U] = {makeEntity(1U)};
    ASSERT_TRUE(w.init(cfgs, 1U));
    int cbCount = 0;
    w.setSafeStateCallback([&]() { ++cbCount; });
    w.checkpointReached(1U);
    w.checkpointReached(1U);
    w.mainFunction();
    EXPECT_EQ(cbCount, 1);
    EXPECT_TRUE(w.hasFailure());
}

TEST(WdgMTest, WindowViolation)
{
    auto& w = wdgm::WdgM::instance();
    wdgm::EntityConfig c = makeEntity(1U, 2U, 2U);
    c.windowMinMs = 10U;
    c.windowMaxMs = 100U;
    wdgm::EntityConfig cfgs[1U] = {c};
    ASSERT_TRUE(w.init(cfgs, 1U));
    int t = 0;
    w.setTickProvider([&]() { return static_cast<uint32_t>(t); });
    int cbCount = 0;
    w.setSafeStateCallback([&]() { ++cbCount; });
    t = 0;
    w.checkpointReached(1U);
    t = 5;
    w.checkpointReached(1U); // too soon -> window violation
    w.mainFunction();
    EXPECT_EQ(cbCount, 1);
    EXPECT_TRUE(w.hasFailure());
}

TEST(WdgMTest, QaMismatch)
{
    auto& w = wdgm::WdgM::instance();
    wdgm::EntityConfig c = makeEntity(1U, 1U, 1U, true);
    wdgm::EntityConfig cfgs[1U] = {c};
    ASSERT_TRUE(w.init(cfgs, 1U));
    int cbCount = 0;
    w.setSafeStateCallback([&]() { ++cbCount; });
    uint32_t ch = w.getChallenge(1U);
    EXPECT_FALSE(w.checkResponse(1U, ch + 1U));
    w.checkpointReached(1U);
    w.mainFunction();
    EXPECT_EQ(cbCount, 1);
    EXPECT_TRUE(w.hasFailure());
}

TEST(WdgMTest, QaPass)
{
    auto& w = wdgm::WdgM::instance();
    wdgm::EntityConfig c = makeEntity(1U, 1U, 1U, true);
    wdgm::EntityConfig cfgs[1U] = {c};
    ASSERT_TRUE(w.init(cfgs, 1U));
    int cbCount = 0;
    w.setSafeStateCallback([&]() { ++cbCount; });
    uint32_t ch = w.getChallenge(1U);
    EXPECT_TRUE(w.checkResponse(1U, ch));
    w.checkpointReached(1U);
    w.mainFunction();
    EXPECT_EQ(cbCount, 0);
    EXPECT_FALSE(w.hasFailure());
}

TEST(WdgMTest, QaCustomVerifierMismatch)
{
    auto& w = wdgm::WdgM::instance();
    wdgm::EntityConfig c = makeEntity(1U, 1U, 1U, true);
    wdgm::EntityConfig cfgs[1U] = {c};
    ASSERT_TRUE(w.init(cfgs, 1U));
    w.setQaVerifier(1U, [](uint32_t challenge, uint32_t response) {
        return response == (challenge * 2U);
    });
    int cbCount = 0;
    w.setSafeStateCallback([&]() { ++cbCount; });
    uint32_t ch = w.getChallenge(1U);
    w.checkResponse(1U, ch * 2U + 1U);
    w.checkpointReached(1U);
    w.mainFunction();
    EXPECT_EQ(cbCount, 1);
}

TEST(WdgMTest, QaPassSurvivesSubsequentCycles)
{
    auto& w = wdgm::WdgM::instance();
    wdgm::EntityConfig c = makeEntity(1U, 1U, 1U, true);
    wdgm::EntityConfig cfgs[1U] = {c};
    ASSERT_TRUE(w.init(cfgs, 1U));
    int cbCount = 0;
    w.setSafeStateCallback([&]() { ++cbCount; });
    uint32_t ch = w.getChallenge(1U);
    EXPECT_TRUE(w.checkResponse(1U, ch));
    for (int i = 0; i < 3; ++i)
    {
        w.checkpointReached(1U);
        w.mainFunction();
        EXPECT_FALSE(w.hasFailure());
        EXPECT_FALSE(w.isEntityFailed(1U));
    }
    EXPECT_EQ(cbCount, 0);
}

TEST(WdgMTest, QaNewChallengeRequiresNewResponse)
{
    auto& w = wdgm::WdgM::instance();
    wdgm::EntityConfig c = makeEntity(1U, 1U, 1U, true);
    wdgm::EntityConfig cfgs[1U] = {c};
    ASSERT_TRUE(w.init(cfgs, 1U));
    int cbCount = 0;
    w.setSafeStateCallback([&]() { ++cbCount; });
    uint32_t const first = w.getChallenge(1U);
    EXPECT_TRUE(w.checkResponse(1U, first));
    w.checkpointReached(1U);
    w.mainFunction();
    EXPECT_FALSE(w.hasFailure());

    uint32_t const second = w.getChallenge(1U);
    EXPECT_NE(second, first);
    w.checkpointReached(1U);
    w.mainFunction();
    EXPECT_TRUE(w.hasFailure());
    EXPECT_TRUE(w.isEntityFailed(1U));
    EXPECT_EQ(cbCount, 1);

    EXPECT_TRUE(w.checkResponse(1U, second));
    w.checkpointReached(1U);
    w.mainFunction();
    EXPECT_FALSE(w.hasFailure());
}

TEST(WdgMTest, SafeStateCallbackLatchedUntilRecovery)
{
    auto& w = wdgm::WdgM::instance();
    wdgm::EntityConfig cfgs[1U] = {makeEntity(1U)};
    ASSERT_TRUE(w.init(cfgs, 1U));
    int cbCount = 0;
    w.setSafeStateCallback([&]() { ++cbCount; });

    w.mainFunction();
    EXPECT_EQ(cbCount, 1);
    EXPECT_TRUE(w.hasFailure());

    w.mainFunction();
    EXPECT_EQ(cbCount, 1);
    EXPECT_TRUE(w.hasFailure());

    w.checkpointReached(1U);
    w.mainFunction();
    EXPECT_FALSE(w.hasFailure());
    EXPECT_EQ(cbCount, 1);

    w.mainFunction();
    EXPECT_TRUE(w.hasFailure());
    EXPECT_EQ(cbCount, 2);
}

TEST(WdgMTest, WindowAllowsTickRollover)
{
    auto& w = wdgm::WdgM::instance();
    wdgm::EntityConfig c = makeEntity(1U, 1U, 2U);
    c.windowMinMs = 10U;
    c.windowMaxMs = 100U;
    wdgm::EntityConfig cfgs[1U] = {c};
    ASSERT_TRUE(w.init(cfgs, 1U));
    uint32_t t = 0xFFFFFFF8U;
    w.setTickProvider([&]() { return t; });
    int cbCount = 0;
    w.setSafeStateCallback([&]() { ++cbCount; });

    t = 0xFFFFFFF8U;
    w.checkpointReached(1U);
    t = 0x00000002U; // elapsed 10 ms across rollover
    w.checkpointReached(1U);
    w.mainFunction();
    EXPECT_FALSE(w.hasFailure());
    EXPECT_EQ(cbCount, 0);
}

TEST(WdgMTest, DeadlineAllowsTickRollover)
{
    auto& w = wdgm::WdgM::instance();
    wdgm::EntityConfig c = makeEntity(1U);
    c.deadlineMaxMs = 100U;
    wdgm::EntityConfig cfgs[1U] = {c};
    ASSERT_TRUE(w.init(cfgs, 1U));
    uint32_t t = 0xFFFFFFF0U;
    w.setTickProvider([&]() { return t; });
    int cbCount = 0;
    w.setSafeStateCallback([&]() { ++cbCount; });

    w.checkpointReached(1U);
    t = 0x00000005U; // elapsed 21 ms across rollover
    w.mainFunction();
    EXPECT_FALSE(w.hasFailure());
    EXPECT_EQ(cbCount, 0);
}