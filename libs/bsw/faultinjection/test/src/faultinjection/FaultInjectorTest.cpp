/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <faultinjection/FaultInjector.h>

#include <cstddef>
#include <cstdint>
#include <string>

#include <gtest/gtest.h>

namespace
{

using faultinjection::FaultId;
using faultinjection::FaultInjector;
using faultinjection::INVALID_FAULT_ID;
using faultinjection::PERMANENT_REMAINING;

/// Tiny component under test: a flash sink whose write can be faulted.
class FaultyFlashSink
{
public:
    explicit FaultyFlashSink(FaultInjector& injector)
    : _injector(injector), _writeFault(injector.defineFault("flash.write"))
    {}

    FaultId writeFaultId() const { return _writeFault; }

    bool write(std::uint8_t value)
    {
        if (faultinjection::faultPoint(_injector, _writeFault))
        {
            return false;
        }
        _lastValue = value;
        ++_writeCount;
        return true;
    }

    std::uint8_t lastValue() const { return _lastValue; }

    std::size_t writeCount() const { return _writeCount; }

private:
    FaultInjector& _injector;
    FaultId _writeFault;
    std::uint8_t _lastValue{0U};
    std::size_t _writeCount{0U};
};

TEST(FaultInjectorTest, DefineFaultReturnsDistinctBoundedIds)
{
    FaultInjector injector;

    FaultId const first  = injector.defineFault("first");
    FaultId const second = injector.defineFault("second");

    EXPECT_NE(first, INVALID_FAULT_ID);
    EXPECT_NE(second, INVALID_FAULT_ID);
    EXPECT_NE(first, second);
    EXPECT_LT(first, FaultInjector::MAX_FAULTS);
    EXPECT_LT(second, FaultInjector::MAX_FAULTS);
}

TEST(FaultInjectorTest, DefineFaultRejectsInvalidName)
{
    FaultInjector injector;

    EXPECT_EQ(INVALID_FAULT_ID, injector.defineFault(nullptr));
    EXPECT_EQ(INVALID_FAULT_ID, injector.defineFault(""));
}

TEST(FaultInjectorTest, DefineFaultIsIdempotentForSameName)
{
    FaultInjector injector;

    FaultId const first  = injector.defineFault("same.name");
    FaultId const second = injector.defineFault("same.name");

    EXPECT_NE(first, INVALID_FAULT_ID);
    EXPECT_EQ(first, second);
}

TEST(FaultInjectorTest, UnknownIdIsRejected)
{
    FaultInjector injector;
    FaultId const unknown = 1234U;

    EXPECT_FALSE(injector.inject(unknown, 1U));
    EXPECT_FALSE(injector.injectPermanent(unknown));
    EXPECT_FALSE(injector.clear(unknown));
    EXPECT_FALSE(injector.isInjected(unknown));
    EXPECT_FALSE(injector.consume(unknown));
    EXPECT_EQ(0U, injector.getRemainingCount(unknown));
}

TEST(FaultInjectorTest, OneShotFaultFiresOnce)
{
    FaultInjector injector;
    FaultId const id = injector.defineFault("one.shot");
    ASSERT_NE(id, INVALID_FAULT_ID);

    EXPECT_FALSE(injector.isInjected(id));
    EXPECT_TRUE(injector.inject(id, 1U));
    EXPECT_TRUE(injector.isInjected(id));
    EXPECT_EQ(1U, injector.getRemainingCount(id));

    EXPECT_TRUE(injector.consume(id));
    EXPECT_FALSE(injector.isInjected(id));
    EXPECT_EQ(0U, injector.getRemainingCount(id));
    EXPECT_FALSE(injector.consume(id));
}

TEST(FaultInjectorTest, MultiShotFaultDecrementsPerConsume)
{
    FaultInjector injector;
    FaultId const id = injector.defineFault("multi.shot");
    ASSERT_NE(id, INVALID_FAULT_ID);

    EXPECT_TRUE(injector.inject(id, 3U));
    EXPECT_TRUE(injector.consume(id));
    EXPECT_EQ(2U, injector.getRemainingCount(id));
    EXPECT_TRUE(injector.consume(id));
    EXPECT_EQ(1U, injector.getRemainingCount(id));
    EXPECT_TRUE(injector.consume(id));
    EXPECT_EQ(0U, injector.getRemainingCount(id));
    EXPECT_FALSE(injector.consume(id));
}

TEST(FaultInjectorTest, InjectReplacesPendingCount)
{
    FaultInjector injector;
    FaultId const id = injector.defineFault("replace.count");
    ASSERT_NE(id, INVALID_FAULT_ID);

    EXPECT_TRUE(injector.inject(id, 5U));
    EXPECT_TRUE(injector.inject(id, 2U));
    EXPECT_EQ(2U, injector.getRemainingCount(id));

    EXPECT_TRUE(injector.inject(id, 0U));
    EXPECT_FALSE(injector.isInjected(id));
    EXPECT_EQ(0U, injector.getRemainingCount(id));
}

TEST(FaultInjectorTest, PermanentFaultAlwaysFiresUntilCleared)
{
    FaultInjector injector;
    FaultId const id = injector.defineFault("permanent");
    ASSERT_NE(id, INVALID_FAULT_ID);

    EXPECT_TRUE(injector.injectPermanent(id));
    EXPECT_TRUE(injector.isInjected(id));
    EXPECT_EQ(PERMANENT_REMAINING, injector.getRemainingCount(id));

    for (std::size_t i = 0U; i < 10U; ++i)
    {
        EXPECT_TRUE(injector.consume(id));
    }
    EXPECT_EQ(PERMANENT_REMAINING, injector.getRemainingCount(id));

    EXPECT_TRUE(injector.clear(id));
    EXPECT_FALSE(injector.isInjected(id));
    EXPECT_EQ(0U, injector.getRemainingCount(id));
    EXPECT_FALSE(injector.consume(id));
}

TEST(FaultInjectorTest, ClearRemovesPendingInjection)
{
    FaultInjector injector;
    FaultId const id = injector.defineFault("clear.me");
    ASSERT_NE(id, INVALID_FAULT_ID);

    EXPECT_TRUE(injector.inject(id, 2U));
    EXPECT_TRUE(injector.clear(id));
    EXPECT_FALSE(injector.isInjected(id));
    EXPECT_EQ(0U, injector.getRemainingCount(id));
    EXPECT_FALSE(injector.consume(id));
}

TEST(FaultInjectorTest, DefineFaultRejectsCapacityOverflow)
{
    FaultInjector injector;

    for (std::size_t i = 0U; i < FaultInjector::MAX_FAULTS; ++i)
    {
        std::string const name = "fault." + std::to_string(i);
        EXPECT_NE(INVALID_FAULT_ID, injector.defineFault(name.c_str()));
    }

    EXPECT_EQ(INVALID_FAULT_ID, injector.defineFault("overflow"));
}

TEST(FaultInjectorTest, DuplicateNameDoesNotConsumeCapacity)
{
    FaultInjector injector;

    FaultId const duplicate = injector.defineFault("duplicate");
    ASSERT_NE(duplicate, INVALID_FAULT_ID);
    EXPECT_EQ(duplicate, injector.defineFault("duplicate"));

    for (std::size_t i = 1U; i < FaultInjector::MAX_FAULTS; ++i)
    {
        std::string const name = "unique." + std::to_string(i);
        EXPECT_NE(INVALID_FAULT_ID, injector.defineFault(name.c_str()));
    }

    EXPECT_EQ(INVALID_FAULT_ID, injector.defineFault("full"));
}

TEST(FaultInjectorTest, ResetDropsDefinitionsAndInjections)
{
    FaultInjector injector;

    FaultId const counted   = injector.defineFault("counted");
    FaultId const permanent = injector.defineFault("permanent");
    ASSERT_NE(counted, INVALID_FAULT_ID);
    ASSERT_NE(permanent, INVALID_FAULT_ID);
    EXPECT_TRUE(injector.inject(counted, 2U));
    EXPECT_TRUE(injector.injectPermanent(permanent));

    injector.reset();

    EXPECT_FALSE(injector.isInjected(counted));
    EXPECT_FALSE(injector.isInjected(permanent));
    EXPECT_FALSE(injector.inject(counted, 1U));

    FaultId const redefined = injector.defineFault("after.reset");
    EXPECT_EQ(0U, redefined);
}

TEST(FaultInjectorTest, SingletonReturnsSameInstance)
{
    FaultInjector& first  = FaultInjector::instance();
    FaultInjector& second = FaultInjector::instance();
    EXPECT_EQ(&first, &second);

    first.reset();
    FaultId const id = first.defineFault("singleton.fault");
    ASSERT_NE(id, INVALID_FAULT_ID);
    EXPECT_TRUE(first.inject(id, 1U));
    EXPECT_TRUE(first.consume(id));
    first.reset();
}

TEST(FaultInjectorIntegrationTest, FlashWriteFailsWhenFaultInjected)
{
    FaultInjector injector;
    FaultyFlashSink sink{injector};

    EXPECT_TRUE(sink.write(0x11U));
    EXPECT_EQ(0x11U, sink.lastValue());
    EXPECT_EQ(1U, sink.writeCount());

    EXPECT_TRUE(injector.inject(sink.writeFaultId(), 1U));
    EXPECT_FALSE(sink.write(0x22U));
    EXPECT_EQ(0x11U, sink.lastValue());
    EXPECT_EQ(1U, sink.writeCount());
    EXPECT_TRUE(sink.write(0x33U));
    EXPECT_EQ(0x33U, sink.lastValue());
    EXPECT_EQ(2U, sink.writeCount());

    EXPECT_TRUE(injector.injectPermanent(sink.writeFaultId()));
    EXPECT_FALSE(sink.write(0x44U));
    EXPECT_FALSE(sink.write(0x55U));
    EXPECT_EQ(0x33U, sink.lastValue());
    EXPECT_EQ(2U, sink.writeCount());

    EXPECT_TRUE(injector.clear(sink.writeFaultId()));
    EXPECT_TRUE(sink.write(0x66U));
    EXPECT_EQ(0x66U, sink.lastValue());
    EXPECT_EQ(3U, sink.writeCount());
}

} // namespace
