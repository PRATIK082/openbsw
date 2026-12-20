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

#include <pfm/ProgramFlowMonitor.h>

namespace
{

struct ErrorSink
{
    size_t count{0U};
    pfm::ErrorInfo last{};

    void onError(pfm::ErrorInfo const& info)
    {
        ++count;
        last = info;
    }
};

pfm::ErrorCallback bind(ErrorSink& sink)
{
    return pfm::ErrorCallback::create<ErrorSink, &ErrorSink::onError>(sink);
}

struct RecoverySink
{
    size_t count{0U};

    void onRecovery() { ++count; }
};

class ProgramFlowMonitorTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        _monitor.clear();
        _monitor.setErrorCallback(pfm::ErrorCallback{});
        _monitor.setRecoveryAction(pfm::RecoveryAction{});
    }

    pfm::ProgramFlowMonitor& _monitor = pfm::ProgramFlowMonitor::instance();
};

/// Registers checkpoints 1 -> 2 -> 3 and context 1.
void configureLinearFlow(pfm::ProgramFlowMonitor& monitor)
{
    ASSERT_TRUE(monitor.addCheckpoint(1U));
    ASSERT_TRUE(monitor.addCheckpoint(2U));
    ASSERT_TRUE(monitor.addCheckpoint(3U));
    ASSERT_TRUE(monitor.addTransition(1U, 2U));
    ASSERT_TRUE(monitor.addTransition(2U, 3U));
    ASSERT_TRUE(monitor.addContext(1U));
}

} // namespace

TEST_F(ProgramFlowMonitorTest, ValidSequencePasses)
{
    ErrorSink sink;
    _monitor.setErrorCallback(bind(sink));
    configureLinearFlow(_monitor);

    EXPECT_TRUE(_monitor.reportCheckpoint(1U, 1U, 0U));
    EXPECT_TRUE(_monitor.reportCheckpoint(1U, 2U, 10U));
    EXPECT_TRUE(_monitor.reportCheckpoint(1U, 3U, 20U));

    EXPECT_EQ(_monitor.getViolationCount(1U), 0U);
    EXPECT_EQ(sink.count, 0U);
    EXPECT_EQ(_monitor.getCurrentCheckpoint(1U), 3U);
}

TEST_F(ProgramFlowMonitorTest, OutOfOrderCheckpointFlagged)
{
    ErrorSink sink;
    _monitor.setErrorCallback(bind(sink));
    configureLinearFlow(_monitor);

    ASSERT_TRUE(_monitor.reportCheckpoint(1U, 1U, 10U));
    EXPECT_FALSE(_monitor.reportCheckpoint(1U, 3U, 42U));

    EXPECT_EQ(_monitor.getViolationCount(1U), 1U);
    EXPECT_EQ(_monitor.getCurrentCheckpoint(1U), 1U);
    EXPECT_EQ(sink.count, 1U);
    EXPECT_EQ(sink.last.context, 1U);
    EXPECT_EQ(sink.last.type, pfm::ErrorType::UnexpectedCheckpoint);
    EXPECT_EQ(sink.last.expected, 1U);
    EXPECT_EQ(sink.last.actual, 3U);
    EXPECT_EQ(sink.last.timestampMs, 42U);
}

TEST_F(ProgramFlowMonitorTest, UnknownCheckpointFlagged)
{
    ErrorSink sink;
    _monitor.setErrorCallback(bind(sink));
    configureLinearFlow(_monitor);

    EXPECT_FALSE(_monitor.reportCheckpoint(1U, 99U, 7U));

    EXPECT_EQ(_monitor.getViolationCount(1U), 1U);
    EXPECT_EQ(sink.count, 1U);
    EXPECT_EQ(sink.last.type, pfm::ErrorType::UnknownCheckpoint);
    EXPECT_EQ(sink.last.expected, pfm::INVALID_CHECKPOINT);
    EXPECT_EQ(sink.last.actual, 99U);
}

TEST_F(ProgramFlowMonitorTest, ContextsAreIndependent)
{
    ASSERT_TRUE(_monitor.addCheckpoint(1U));
    ASSERT_TRUE(_monitor.addCheckpoint(2U));
    ASSERT_TRUE(_monitor.addCheckpoint(3U));
    ASSERT_TRUE(_monitor.addTransition(1U, 2U));
    ASSERT_TRUE(_monitor.addTransition(2U, 3U));
    ASSERT_TRUE(_monitor.addContext(1U));
    ASSERT_TRUE(_monitor.addContext(2U));

    ASSERT_TRUE(_monitor.reportCheckpoint(1U, 1U, 0U));
    ASSERT_TRUE(_monitor.reportCheckpoint(2U, 1U, 0U));

    EXPECT_TRUE(_monitor.reportCheckpoint(1U, 2U, 5U));
    EXPECT_FALSE(_monitor.reportCheckpoint(2U, 3U, 6U));

    EXPECT_EQ(_monitor.getViolationCount(1U), 0U);
    EXPECT_EQ(_monitor.getViolationCount(2U), 1U);
    EXPECT_EQ(_monitor.getCurrentCheckpoint(1U), 2U);
    EXPECT_EQ(_monitor.getCurrentCheckpoint(2U), 1U);
}

TEST_F(ProgramFlowMonitorTest, DeadlineMissFlagged)
{
    ErrorSink sink;
    _monitor.setErrorCallback(bind(sink));

    pfm::CheckpointConfig config{};
    config.id            = 1U;
    config.maxIntervalMs = 100U;
    ASSERT_TRUE(_monitor.addCheckpoint(config));
    ASSERT_TRUE(_monitor.addContext(1U));

    ASSERT_TRUE(_monitor.reportCheckpoint(1U, 1U, 0U));
    EXPECT_TRUE(_monitor.isDeadlineActive(1U));

    _monitor.mainFunction(50U);
    EXPECT_EQ(_monitor.getMissedDeadlineCount(1U), 0U);

    _monitor.mainFunction(101U);
    EXPECT_EQ(_monitor.getMissedDeadlineCount(1U), 1U);
    EXPECT_EQ(sink.count, 1U);
    EXPECT_EQ(sink.last.type, pfm::ErrorType::DeadlineMissed);
    EXPECT_EQ(sink.last.expected, 1U);
    EXPECT_EQ(sink.last.actual, pfm::INVALID_CHECKPOINT);
    EXPECT_FALSE(_monitor.isDeadlineActive(1U));

    // A missed deadline is reported once, not on every mainFunction().
    _monitor.mainFunction(200U);
    EXPECT_EQ(_monitor.getMissedDeadlineCount(1U), 1U);
}

TEST_F(ProgramFlowMonitorTest, DeadlineMetNotFlagged)
{
    ErrorSink sink;
    _monitor.setErrorCallback(bind(sink));

    ASSERT_TRUE(_monitor.addCheckpoint(1U, 0U, 100U));
    ASSERT_TRUE(_monitor.addCheckpoint(2U));
    ASSERT_TRUE(_monitor.addTransition(1U, 2U));
    ASSERT_TRUE(_monitor.addContext(1U));

    ASSERT_TRUE(_monitor.reportCheckpoint(1U, 1U, 0U));
    _monitor.mainFunction(50U);
    ASSERT_TRUE(_monitor.reportCheckpoint(1U, 2U, 60U));

    _monitor.mainFunction(1000U);
    EXPECT_EQ(_monitor.getMissedDeadlineCount(1U), 0U);
    EXPECT_EQ(sink.count, 0U);
}

TEST_F(ProgramFlowMonitorTest, DeadlineRearmedByNextCheckpoint)
{
    ASSERT_TRUE(_monitor.addCheckpoint(1U, 0U, 100U));
    ASSERT_TRUE(_monitor.addCheckpoint(2U, 0U, 100U));
    ASSERT_TRUE(_monitor.addTransition(1U, 2U));
    ASSERT_TRUE(_monitor.addContext(1U));

    ASSERT_TRUE(_monitor.reportCheckpoint(1U, 1U, 0U));
    ASSERT_TRUE(_monitor.reportCheckpoint(1U, 2U, 50U));

    _monitor.mainFunction(120U);
    EXPECT_EQ(_monitor.getMissedDeadlineCount(1U), 0U);

    _monitor.mainFunction(151U);
    EXPECT_EQ(_monitor.getMissedDeadlineCount(1U), 1U);
}

TEST_F(ProgramFlowMonitorTest, DeadlineWrapAround)
{
    ASSERT_TRUE(_monitor.addCheckpoint(1U, 0U, 10U));
    ASSERT_TRUE(_monitor.addContext(1U));

    ASSERT_TRUE(_monitor.reportCheckpoint(1U, 1U, 0xFFFFFFF0U));

    _monitor.mainFunction(0xFFFFFFF5U); // 5 ms after the checkpoint
    EXPECT_EQ(_monitor.getMissedDeadlineCount(1U), 0U);

    _monitor.mainFunction(0x00000000U); // 16 ms after the checkpoint -> missed
    EXPECT_EQ(_monitor.getMissedDeadlineCount(1U), 1U);
}

TEST_F(ProgramFlowMonitorTest, ResetClearsState)
{
    configureLinearFlow(_monitor);
    ASSERT_TRUE(_monitor.reportCheckpoint(1U, 1U, 0U));
    ASSERT_FALSE(_monitor.reportCheckpoint(1U, 3U, 1U));
    ASSERT_EQ(_monitor.getViolationCount(1U), 1U);

    EXPECT_TRUE(_monitor.reset(1U));
    EXPECT_EQ(_monitor.getViolationCount(1U), 0U);
    EXPECT_EQ(_monitor.getCurrentCheckpoint(1U), pfm::INVALID_CHECKPOINT);

    EXPECT_TRUE(_monitor.reportCheckpoint(1U, 1U, 2U));
    EXPECT_TRUE(_monitor.reportCheckpoint(1U, 2U, 3U));
    EXPECT_EQ(_monitor.getViolationCount(1U), 0U);
}

TEST_F(ProgramFlowMonitorTest, ResetAllClearsContexts)
{
    configureLinearFlow(_monitor);
    ASSERT_TRUE(_monitor.addContext(2U));

    ASSERT_TRUE(_monitor.reportCheckpoint(1U, 1U, 0U));
    ASSERT_TRUE(_monitor.reportCheckpoint(2U, 1U, 0U));
    ASSERT_FALSE(_monitor.reportCheckpoint(1U, 3U, 1U));
    ASSERT_FALSE(_monitor.reportCheckpoint(2U, 3U, 1U));

    _monitor.resetAll();

    EXPECT_EQ(_monitor.getViolationCount(1U), 0U);
    EXPECT_EQ(_monitor.getViolationCount(2U), 0U);
    EXPECT_EQ(_monitor.getCurrentCheckpoint(1U), pfm::INVALID_CHECKPOINT);
    EXPECT_EQ(_monitor.getCurrentCheckpoint(2U), pfm::INVALID_CHECKPOINT);
}

TEST_F(ProgramFlowMonitorTest, ResetOnErrorClearsFlowState)
{
    ASSERT_TRUE(_monitor.addCheckpoint(1U));
    ASSERT_TRUE(_monitor.addCheckpoint(2U));
    ASSERT_TRUE(_monitor.addCheckpoint(3U));
    ASSERT_TRUE(_monitor.addTransition(1U, 2U));
    ASSERT_TRUE(_monitor.addContext(1U, pfm::INVALID_CHECKPOINT, true));

    ASSERT_TRUE(_monitor.reportCheckpoint(1U, 1U, 0U));
    ASSERT_FALSE(_monitor.reportCheckpoint(1U, 3U, 1U));

    EXPECT_EQ(_monitor.getCurrentCheckpoint(1U), pfm::INVALID_CHECKPOINT);
    EXPECT_TRUE(_monitor.reportCheckpoint(1U, 1U, 2U));
}

TEST_F(ProgramFlowMonitorTest, KeepsStateOnErrorByDefault)
{
    configureLinearFlow(_monitor);

    ASSERT_TRUE(_monitor.reportCheckpoint(1U, 1U, 0U));
    ASSERT_FALSE(_monitor.reportCheckpoint(1U, 3U, 1U));

    EXPECT_EQ(_monitor.getCurrentCheckpoint(1U), 1U);
    EXPECT_TRUE(_monitor.reportCheckpoint(1U, 2U, 2U));
}

TEST_F(ProgramFlowMonitorTest, EntryCheckpointAccepted)
{
    ASSERT_TRUE(_monitor.addCheckpoint(1U));
    ASSERT_TRUE(_monitor.addCheckpoint(2U));
    ASSERT_TRUE(_monitor.addTransition(1U, 2U));
    ASSERT_TRUE(_monitor.addContext(1U, 2U));

    // Checkpoint 2 has a predecessor, but is accepted as configured entry.
    EXPECT_TRUE(_monitor.reportCheckpoint(1U, 2U, 0U));
}

TEST_F(ProgramFlowMonitorTest, StartRequiresRootOrEntryCheckpoint)
{
    ASSERT_TRUE(_monitor.addCheckpoint(1U));
    ASSERT_TRUE(_monitor.addCheckpoint(2U));
    ASSERT_TRUE(_monitor.addTransition(1U, 2U));
    ASSERT_TRUE(_monitor.addContext(1U));

    EXPECT_FALSE(_monitor.reportCheckpoint(1U, 2U, 0U));
    EXPECT_EQ(_monitor.getViolationCount(1U), 1U);
    EXPECT_TRUE(_monitor.reportCheckpoint(1U, 1U, 1U));
}

TEST_F(ProgramFlowMonitorTest, RecoveryActionInvoked)
{
    RecoverySink recovery;
    _monitor.setRecoveryAction(
        pfm::RecoveryAction::create<RecoverySink, &RecoverySink::onRecovery>(recovery));

    ASSERT_TRUE(_monitor.addCheckpoint(1U));
    ASSERT_TRUE(_monitor.addContext(1U));

    EXPECT_FALSE(_monitor.reportCheckpoint(1U, 99U, 0U));
    EXPECT_EQ(recovery.count, 1U);

    ASSERT_TRUE(_monitor.reportCheckpoint(1U, 1U, 1U));
    EXPECT_FALSE(_monitor.reportCheckpoint(1U, 99U, 2U));
    EXPECT_EQ(recovery.count, 2U);
}

TEST_F(ProgramFlowMonitorTest, DuplicateCheckpointRejected)
{
    EXPECT_TRUE(_monitor.addCheckpoint(1U));
    EXPECT_FALSE(_monitor.addCheckpoint(1U));
    EXPECT_FALSE(_monitor.addCheckpoint(pfm::INVALID_CHECKPOINT));
    EXPECT_EQ(_monitor.getCheckpointCount(), 1U);
}

TEST_F(ProgramFlowMonitorTest, DuplicateContextRejected)
{
    EXPECT_TRUE(_monitor.addContext(1U));
    EXPECT_FALSE(_monitor.addContext(1U));
    EXPECT_FALSE(_monitor.addContext(pfm::INVALID_CONTEXT));
    EXPECT_EQ(_monitor.getContextCount(), 1U);
}

TEST_F(ProgramFlowMonitorTest, TransitionToUnknownCheckpointRejected)
{
    ASSERT_TRUE(_monitor.addCheckpoint(1U));
    EXPECT_FALSE(_monitor.addTransition(1U, 99U));
    EXPECT_FALSE(_monitor.addTransition(99U, 1U));
}

TEST_F(ProgramFlowMonitorTest, ValidateConfigurationRejectsUnknownMaskBits)
{
    ASSERT_TRUE(_monitor.addCheckpoint(1U));
    ASSERT_TRUE(_monitor.addCheckpoint(2U, uint32_t{1U} << 5U));

    EXPECT_FALSE(_monitor.validateConfiguration());
}

TEST_F(ProgramFlowMonitorTest, ValidateConfigurationRejectsUnknownEntryCheckpoint)
{
    ASSERT_TRUE(_monitor.addCheckpoint(1U));
    ASSERT_TRUE(_monitor.addContext(1U, 99U));

    EXPECT_FALSE(_monitor.validateConfiguration());
}

TEST_F(ProgramFlowMonitorTest, ValidateConfigurationAcceptsConsistentGraph)
{
    configureLinearFlow(_monitor);

    EXPECT_TRUE(_monitor.validateConfiguration());
}

TEST_F(ProgramFlowMonitorTest, CapacityLimitsEnforced)
{
    for (size_t i = 0U; i < pfm::MAX_CHECKPOINTS; ++i)
    {
        EXPECT_TRUE(_monitor.addCheckpoint(static_cast<pfm::CheckpointId>(i)));
    }
    EXPECT_FALSE(_monitor.addCheckpoint(static_cast<pfm::CheckpointId>(pfm::MAX_CHECKPOINTS)));

    for (size_t i = 0U; i < pfm::MAX_CONTEXTS; ++i)
    {
        EXPECT_TRUE(_monitor.addContext(static_cast<pfm::ContextId>(i)));
    }
    EXPECT_FALSE(_monitor.addContext(static_cast<pfm::ContextId>(pfm::MAX_CONTEXTS)));
}

TEST_F(ProgramFlowMonitorTest, UnknownContextRejected)
{
    EXPECT_FALSE(_monitor.reportCheckpoint(42U, 1U));
    EXPECT_FALSE(_monitor.reset(42U));
    EXPECT_EQ(_monitor.getViolationCount(42U), 0U);
    EXPECT_EQ(_monitor.getCurrentCheckpoint(42U), pfm::INVALID_CHECKPOINT);
}
