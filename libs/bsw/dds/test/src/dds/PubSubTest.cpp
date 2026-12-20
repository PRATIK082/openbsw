/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <dds/PubSub.h>
#include <dds/RtpsCodec.h>
#include <dds/RtpsTypes.h>

#include <cstddef>
#include <cstdint>

#include <etl/vector.h>
#include <gtest/gtest.h>

namespace
{

struct Collector
{
    static constexpr std::size_t CAPACITY = 16U;

    etl::vector<int, CAPACITY> samples;
    std::uint32_t calls = 0U;

    void onSample(int const& value)
    {
        ++calls;
        samples.push_back(value);
    }
};

using IntReader = dds::DataReader<int>;

IntReader::SampleCallback makeCallback(Collector& collector)
{
    return IntReader::SampleCallback::create<Collector, &Collector::onSample>(collector);
}

dds::GuidPrefix makePrefix()
{
    dds::GuidPrefix prefix{};
    prefix[0]  = 0xaaU;
    prefix[11] = 0xbbU;
    return prefix;
}

} // namespace

TEST(PubSubTest, ParticipantGuid)
{
    dds::GuidPrefix const prefix = makePrefix();
    dds::Participant<int> const participant(prefix);

    EXPECT_EQ(participant.prefix(), prefix);
    EXPECT_EQ(participant.guid().prefix, prefix);
    EXPECT_EQ(participant.guid().entityId, dds::entity::PARTICIPANT);
}

TEST(PubSubTest, BestEffortDeliversToSingleReader)
{
    dds::Participant<int> participant(makePrefix());
    Collector collector;

    auto* writer = participant.createWriter("numbers", 4U);
    auto* reader = participant.createReader(
        "numbers", dds::Reliability::BestEffort, makeCallback(collector));
    ASSERT_NE(writer, nullptr);
    ASSERT_NE(reader, nullptr);

    writer->write(1);
    writer->write(2);
    writer->write(3);

    ASSERT_EQ(collector.samples.size(), 3U);
    EXPECT_EQ(collector.samples[0], 1);
    EXPECT_EQ(collector.samples[1], 2);
    EXPECT_EQ(collector.samples[2], 3);
    EXPECT_EQ(collector.calls, 3U);
    EXPECT_EQ(reader->deliveredCount(), 3U);
    EXPECT_EQ(reader->lastDelivered().value(), 3U);
    EXPECT_EQ(writer->lastSequenceNumber().value(), 3U);
}

TEST(PubSubTest, DeliversToManyReaders)
{
    dds::Participant<int> participant(makePrefix());
    Collector collector1;
    Collector collector2;
    Collector collector3;

    auto* writer = participant.createWriter("multi", 4U);
    ASSERT_NE(writer, nullptr);
    ASSERT_NE(
        participant.createReader("multi", dds::Reliability::BestEffort, makeCallback(collector1)),
        nullptr);
    ASSERT_NE(
        participant.createReader("multi", dds::Reliability::Reliable, makeCallback(collector2)),
        nullptr);
    ASSERT_NE(
        participant.createReader("multi", dds::Reliability::BestEffort, makeCallback(collector3)),
        nullptr);

    writer->write(42);
    writer->write(43);

    for (Collector const* collector : {&collector1, &collector2, &collector3})
    {
        ASSERT_EQ(collector->samples.size(), 2U);
        EXPECT_EQ(collector->samples[0], 42);
        EXPECT_EQ(collector->samples[1], 43);
    }
}

TEST(PubSubTest, TopicIsolation)
{
    dds::Participant<int> participant(makePrefix());
    Collector collector;

    auto* writer = participant.createWriter("topic-a", 4U);
    ASSERT_NE(writer, nullptr);
    ASSERT_NE(
        participant.createReader("topic-b", dds::Reliability::BestEffort, makeCallback(collector)),
        nullptr);

    writer->write(1);
    EXPECT_TRUE(collector.samples.empty());
}

TEST(PubSubTest, HistoryDepthEviction)
{
    dds::Participant<int> participant(makePrefix());
    auto* writer = participant.createWriter("history", 2U);
    ASSERT_NE(writer, nullptr);

    writer->write(10);
    writer->write(20);
    writer->write(30);

    EXPECT_EQ(writer->historySize(), 2U);
    EXPECT_EQ(writer->droppedCount(), 1U);
    EXPECT_EQ(writer->lastSequenceNumber().value(), 3U);

    dds::HeartbeatSubmessage const heartbeat = writer->heartbeat();
    EXPECT_EQ(heartbeat.firstSN.value(), 2U);
    EXPECT_EQ(heartbeat.lastSN.value(), 3U);
    EXPECT_EQ(writer->heartbeat().count, heartbeat.count + 1);
}

TEST(PubSubTest, BestEffortReaderOnlySeesNewSamples)
{
    dds::Participant<int> participant(makePrefix());
    auto* writer = participant.createWriter("late", 4U);
    ASSERT_NE(writer, nullptr);
    writer->write(1);
    writer->write(2);

    Collector collector;
    auto* reader
        = participant.createReader("late", dds::Reliability::BestEffort, makeCallback(collector));
    ASSERT_NE(reader, nullptr);
    writer->write(3);

    ASSERT_EQ(collector.samples.size(), 1U);
    EXPECT_EQ(collector.samples[0], 3);
    EXPECT_EQ(reader->lastDelivered().value(), 3U);
}

TEST(PubSubTest, ReliableRetransmission)
{
    dds::Participant<int> participant(makePrefix());
    auto* writer = participant.createWriter("reliable", 4U);
    ASSERT_NE(writer, nullptr);
    writer->write(10);
    writer->write(20);
    writer->write(30);

    Collector collector;
    auto* reader
        = participant.createReader("reliable", dds::Reliability::Reliable, makeCallback(collector));
    ASSERT_NE(reader, nullptr);

    // Sequence number 4 arrives while 1..3 are still missing.
    writer->write(40);

    EXPECT_TRUE(collector.samples.empty());
    EXPECT_EQ(reader->lastDelivered().value(), 0U);
    EXPECT_EQ(reader->outOfOrderCount(), 1U);

    dds::AckNackSubmessage const ackNack = reader->buildAckNack();
    EXPECT_EQ(ackNack.readerId, reader->entityId());
    EXPECT_EQ(ackNack.writerId, writer->entityId());
    ASSERT_EQ(ackNack.numBits, 4U);
    EXPECT_TRUE(ackNack.bit(0U));
    EXPECT_TRUE(ackNack.bit(1U));
    EXPECT_TRUE(ackNack.bit(2U));
    EXPECT_FALSE(ackNack.bit(3U));

    EXPECT_EQ(writer->handleAckNack(ackNack), 3U);
    EXPECT_EQ(writer->retransmitMisses(), 0U);

    ASSERT_EQ(collector.samples.size(), 4U);
    EXPECT_EQ(collector.samples[0], 10);
    EXPECT_EQ(collector.samples[1], 20);
    EXPECT_EQ(collector.samples[2], 30);
    EXPECT_EQ(collector.samples[3], 40);
    EXPECT_EQ(reader->lastDelivered().value(), 4U);
    EXPECT_EQ(reader->deliveredCount(), 4U);

    dds::AckNackSubmessage const nextAckNack = reader->buildAckNack();
    EXPECT_EQ(nextAckNack.numBits, 0U);
}

TEST(PubSubTest, ReliableRetransmissionReportsMissingHistory)
{
    dds::Participant<int> participant(makePrefix());
    auto* writer = participant.createWriter("misses", 2U);
    ASSERT_NE(writer, nullptr);
    writer->write(1);
    writer->write(2);
    writer->write(3);

    Collector collector;
    auto* reader
        = participant.createReader("misses", dds::Reliability::Reliable, makeCallback(collector));
    ASSERT_NE(reader, nullptr);
    writer->write(4);

    dds::AckNackSubmessage const ackNack = reader->buildAckNack();
    ASSERT_EQ(ackNack.numBits, 4U);
    EXPECT_EQ(writer->handleAckNack(ackNack), 1U);
    EXPECT_EQ(writer->retransmitMisses(), 2U);
    EXPECT_TRUE(collector.samples.empty());
    EXPECT_EQ(reader->outOfOrderCount(), 2U);
}

TEST(PubSubTest, ReaderWithoutCallbackStillAdvances)
{
    dds::Participant<int> participant(makePrefix());
    auto* writer = participant.createWriter("nocb", 4U);
    auto* reader = participant.createReader("nocb");
    ASSERT_NE(writer, nullptr);
    ASSERT_NE(reader, nullptr);

    writer->write(1);
    EXPECT_EQ(reader->deliveredCount(), 1U);
    EXPECT_EQ(reader->lastDelivered().value(), 1U);
}

TEST(PubSubTest, ParticipantCapacityIsBounded)
{
    dds::Participant<int> participant(makePrefix());

    for (std::size_t i = 0U; i < dds::MAX_WRITERS; ++i)
    {
        ASSERT_NE(participant.createWriter("writers"), nullptr);
    }
    EXPECT_EQ(participant.createWriter("writers"), nullptr);

    for (std::size_t i = 0U; i < dds::MAX_READERS; ++i)
    {
        ASSERT_NE(participant.createReader("readers"), nullptr);
    }
    EXPECT_EQ(participant.createReader("readers"), nullptr);
}

TEST(PubSubTest, RejectsInvalidConfiguration)
{
    dds::Participant<int> participant(makePrefix());

    EXPECT_EQ(participant.createWriter(nullptr), nullptr);
    EXPECT_EQ(participant.createWriter("topic", 0U), nullptr);
    EXPECT_EQ(
        participant.createWriter("topic", static_cast<std::uint16_t>(dds::MAX_HISTORY_DEPTH + 1U)),
        nullptr);
    EXPECT_EQ(participant.createReader(nullptr), nullptr);

    char const* const tooLong = "0123456789012345678901234567890123456789";
    EXPECT_EQ(participant.createWriter(tooLong), nullptr);
    EXPECT_EQ(participant.createReader(tooLong), nullptr);
}
