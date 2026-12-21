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
 * \ingroup dds
 * \req SYS-MW-001 DDS-like pub/sub with reliability and history.
 * \trace TEST: PubSubTest (libs/bsw/dds/test)
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

#include <dds/RtpsCodec.h>
#include <dds/RtpsTypes.h>
#include <etl/delegate.h>
#include <etl/string.h>
#include <etl/vector.h>

namespace dds
{

/// Maximum length of a topic name, excluding the terminating null character.
inline constexpr std::size_t MAX_TOPIC_LENGTH = 32U;

/// Maximum number of writers owned by one participant.
inline constexpr std::size_t MAX_WRITERS = 8U;

/// Maximum number of readers owned by one participant.
inline constexpr std::size_t MAX_READERS = 8U;

/// Maximum configurable history depth of a writer.
inline constexpr std::size_t MAX_HISTORY_DEPTH = 16U;

/// Maximum number of out-of-order samples buffered by a reliable reader.
inline constexpr std::size_t MAX_PENDING_SAMPLES = 8U;

/// Default history depth of a writer.
inline constexpr std::uint16_t DEFAULT_HISTORY_DEPTH = 4U;

/// Maximum number of bitmap bits requested by one ACKNACK of a reader.
inline constexpr std::uint32_t MAX_READER_ACKNACK_BITS = 32U;

/// Quality of service of a reader.
enum class Reliability : std::uint8_t
{
    /// Samples are delivered as they arrive, gaps are accepted.
    BestEffort,
    /// Samples are delivered in order, missing samples are requested again.
    Reliable,
};

template<typename T>
class Participant;

/**
 * Receives samples of one topic.
 *
 * A best-effort reader delivers every sample immediately. A reliable reader
 * delivers samples in sequence-number order, buffers out-of-order samples in a
 * bounded window, and can build an ACKNACK for the missing sequence numbers
 * announced by the last HEARTBEAT.
 *
 * The class is not internally synchronized.
 */
template<typename T>
class DataReader
{
public:
    using SampleCallback = etl::delegate<void(T const&)>;

    DataReader(
        EntityId const& entityId,
        char const* topic,
        Reliability reliability,
        SampleCallback callback)
    : entityId_(entityId), topic_(topic), reliability_(reliability), callback_(callback)
    {}

    EntityId const& entityId() const { return entityId_; }

    char const* topic() const { return topic_.c_str(); }

    etl::string<MAX_TOPIC_LENGTH> const& topicName() const { return topic_; }

    Reliability reliability() const { return reliability_; }

    bool isReliable() const { return reliability_ == Reliability::Reliable; }

    /// Remember the last HEARTBEAT received from a writer.
    void onHeartbeat(HeartbeatSubmessage const& heartbeat) { heartbeat_ = heartbeat; }

    HeartbeatSubmessage const& heartbeat() const { return heartbeat_; }

    /// Deliver one sample. Called by the participant on behalf of a writer.
    void onSample(SequenceNumber const& sn, T const& sample)
    {
        if (sn <= lastDelivered_)
        {
            ++duplicates_;
            return;
        }

        SequenceNumber const expected = nextAfter(lastDelivered_);
        if (!isReliable() || (sn == expected))
        {
            deliver(sn, sample);
            drainPending();
            return;
        }

        if (containsPending(sn))
        {
            ++duplicates_;
            return;
        }
        if (pending_.full())
        {
            ++dropped_;
            return;
        }

        pending_.push_back(PendingSample{sn, sample});
        ++outOfOrder_;
    }

    /// Sequence number of the last sample handed to the callback.
    SequenceNumber lastDelivered() const { return lastDelivered_; }

    /// Number of samples handed to the callback.
    std::uint32_t deliveredCount() const { return delivered_; }

    /// Number of samples discarded because their sequence number was old.
    std::uint32_t duplicateCount() const { return duplicates_; }

    /// Number of samples buffered because they arrived out of order.
    std::uint32_t outOfOrderCount() const { return outOfOrder_; }

    /// Number of samples discarded because the reorder window was full.
    std::uint32_t droppedCount() const { return dropped_; }

    /// Build the ACKNACK that requests the missing samples announced by the
    /// last HEARTBEAT. The count field is incremented on every call.
    AckNackSubmessage buildAckNack()
    {
        AckNackSubmessage ackNack;
        ackNack.readerId   = entityId_;
        ackNack.writerId   = heartbeat_.writerId;
        ackNack.bitmapBase = nextAfter(lastDelivered_);

        if (heartbeat_.lastSN >= ackNack.bitmapBase)
        {
            std::uint64_t const span = heartbeat_.lastSN.value() - ackNack.bitmapBase.value() + 1U;
            ackNack.numBits          = static_cast<std::uint32_t>(
                (span > MAX_READER_ACKNACK_BITS) ? MAX_READER_ACKNACK_BITS : span);
        }

        for (std::uint32_t index = 0U; index < ackNack.numBits; ++index)
        {
            SequenceNumber const sn = ackNack.bitmapBase + index;
            if (!containsPending(sn))
            {
                ackNack.setBit(index);
            }
        }

        ackNack.count = ++ackNackCount_;
        return ackNack;
    }

private:
    struct PendingSample
    {
        SequenceNumber sn;
        T sample;
    };

    static SequenceNumber nextAfter(SequenceNumber const& sn)
    {
        SequenceNumber next = sn;
        next.increment();
        return next;
    }

    bool containsPending(SequenceNumber const& sn) const
    {
        for (PendingSample const& pending : pending_)
        {
            if (pending.sn == sn)
            {
                return true;
            }
        }
        return false;
    }

    void deliver(SequenceNumber const& sn, T const& sample)
    {
        lastDelivered_ = sn;
        ++delivered_;
        if (callback_.is_valid())
        {
            callback_(sample);
        }
    }

    void drainPending()
    {
        bool progress = true;
        while (progress)
        {
            progress                      = false;
            SequenceNumber const expected = nextAfter(lastDelivered_);
            for (auto it = pending_.begin(); it != pending_.end(); ++it)
            {
                if (it->sn == expected)
                {
                    T const sample = it->sample;
                    pending_.erase(it);
                    deliver(expected, sample);
                    progress = true;
                    break;
                }
            }
        }
    }

    EntityId entityId_;
    etl::string<MAX_TOPIC_LENGTH> topic_;
    Reliability reliability_;
    SampleCallback callback_;
    SequenceNumber lastDelivered_;
    HeartbeatSubmessage heartbeat_;
    etl::vector<PendingSample, MAX_PENDING_SAMPLES> pending_;
    std::uint32_t delivered_   = 0U;
    std::uint32_t duplicates_  = 0U;
    std::uint32_t outOfOrder_  = 0U;
    std::uint32_t dropped_     = 0U;
    std::int32_t ackNackCount_ = 0;
};

/**
 * Publishes samples of one topic.
 *
 * Every write is appended to a bounded history cache. The oldest sample is
 * evicted when the configured depth is exceeded. The writer keeps the sequence
 * numbers needed to answer ACKNACK requests of reliable readers.
 *
 * The class is not internally synchronized.
 */
template<typename T>
class DataWriter
{
public:
    DataWriter(
        Participant<T>& participant,
        EntityId const& entityId,
        char const* topic,
        std::uint16_t historyDepth)
    : participant_(&participant), entityId_(entityId), topic_(topic), historyDepth_(historyDepth)
    {}

    EntityId const& entityId() const { return entityId_; }

    char const* topic() const { return topic_.c_str(); }

    etl::string<MAX_TOPIC_LENGTH> const& topicName() const { return topic_; }

    std::uint16_t historyDepth() const { return historyDepth_; }

    std::size_t historySize() const { return history_.size(); }

    /// Number of samples evicted from the history cache.
    std::uint32_t droppedCount() const { return dropped_; }

    /// Sequence number of the last written sample.
    SequenceNumber lastSequenceNumber() const { return lastSN_; }

    /// Number of ACKNACK requests that could not be served from the history.
    std::uint32_t retransmitMisses() const { return retransmitMisses_; }

    /// Serialize one sample and deliver it to all readers of the topic.
    SequenceNumber write(T const& sample);

    /// Build a HEARTBEAT for the current history. The count field is
    /// incremented on every call.
    HeartbeatSubmessage heartbeat()
    {
        HeartbeatSubmessage hb;
        hb.readerId = entity::UNKNOWN;
        hb.writerId = entityId_;
        hb.firstSN  = history_.empty() ? (lastSN_ + 1U) : history_.front().sn;
        hb.lastSN   = lastSN_;
        hb.count    = ++heartbeatCount_;
        return hb;
    }

    /// Re-deliver every sample requested by \p ackNack from the history.
    /// Returns the number of retransmitted samples.
    std::uint32_t handleAckNack(AckNackSubmessage const& ackNack);

private:
    friend class Participant<T>;

    struct HistoryEntry
    {
        SequenceNumber sn;
        T sample;
    };

    HistoryEntry const* findHistory(SequenceNumber const& sn) const
    {
        for (HistoryEntry const& entry : history_)
        {
            if (entry.sn == sn)
            {
                return &entry;
            }
        }
        return nullptr;
    }

    Participant<T>* participant_;
    EntityId entityId_;
    etl::string<MAX_TOPIC_LENGTH> topic_;
    std::uint16_t historyDepth_;
    etl::vector<HistoryEntry, MAX_HISTORY_DEPTH> history_;
    SequenceNumber lastSN_;
    std::uint32_t dropped_          = 0U;
    std::uint32_t retransmitMisses_ = 0U;
    std::int32_t heartbeatCount_    = 0;
};

/**
 * Owns the endpoints of one data type and one GUID prefix.
 *
 * The participant is intentionally a template: endpoints of different types
 * are separate participants in this minimal implementation. Capacity is fixed
 * at compile time and no memory is allocated dynamically.
 *
 * The class is not internally synchronized.
 */
template<typename T>
class Participant
{
public:
    explicit Participant(GuidPrefix const& prefix) : prefix_(prefix) {}

    GuidPrefix const& prefix() const { return prefix_; }

    Guid guid() const
    {
        Guid guid;
        guid.prefix   = prefix_;
        guid.entityId = entity::PARTICIPANT;
        return guid;
    }

    /// Create a writer. Returns nullptr when the participant is full, the
    /// topic is invalid, or the history depth is out of range.
    DataWriter<T>*
    createWriter(char const* topic, std::uint16_t historyDepth = DEFAULT_HISTORY_DEPTH)
    {
        if ((topic == nullptr) || (historyDepth == 0U)
            || (static_cast<std::size_t>(historyDepth) > MAX_HISTORY_DEPTH)
            || (std::strlen(topic) > MAX_TOPIC_LENGTH) || writers_.full())
        {
            return nullptr;
        }

        EntityId const entityId = EntityId::fromKey(nextWriterKey_, EntityKind::UserWriterNoKey);
        writers_.push_back(DataWriter<T>(*this, entityId, topic, historyDepth));
        ++nextWriterKey_;
        return &writers_.back();
    }

    /// Create a reader. Returns nullptr when the participant is full or the
    /// topic is invalid.
    DataReader<T>* createReader(
        char const* topic,
        Reliability reliability                         = Reliability::BestEffort,
        typename DataReader<T>::SampleCallback callback = typename DataReader<T>::SampleCallback())
    {
        if ((topic == nullptr) || (std::strlen(topic) > MAX_TOPIC_LENGTH) || readers_.full())
        {
            return nullptr;
        }

        EntityId const entityId = EntityId::fromKey(nextReaderKey_, EntityKind::UserReaderNoKey);
        readers_.push_back(DataReader<T>(entityId, topic, reliability, callback));
        ++nextReaderKey_;
        return &readers_.back();
    }

    std::size_t writerCount() const { return writers_.size(); }

    std::size_t readerCount() const { return readers_.size(); }

private:
    friend class DataWriter<T>;

    /// Hand one sample to every reader of the writer's topic.
    void deliver(
        DataWriter<T> const& writer,
        SequenceNumber const& sn,
        T const& sample,
        HeartbeatSubmessage const& hb)
    {
        for (DataReader<T>& reader : readers_)
        {
            if (reader.topicName() != writer.topicName())
            {
                continue;
            }
            reader.onHeartbeat(hb);
            reader.onSample(sn, sample);
        }
    }

    DataReader<T>* findReader(EntityId const& entityId)
    {
        for (DataReader<T>& reader : readers_)
        {
            if (reader.entityId() == entityId)
            {
                return &reader;
            }
        }
        return nullptr;
    }

    GuidPrefix prefix_;
    etl::vector<DataWriter<T>, MAX_WRITERS> writers_;
    etl::vector<DataReader<T>, MAX_READERS> readers_;
    std::uint32_t nextWriterKey_ = 1U;
    std::uint32_t nextReaderKey_ = 1U;
};

template<typename T>
SequenceNumber DataWriter<T>::write(T const& sample)
{
    SequenceNumber sn = lastSN_;
    sn.increment();
    lastSN_ = sn;

    if (history_.size() >= static_cast<std::size_t>(historyDepth_))
    {
        history_.erase(history_.begin());
        ++dropped_;
    }
    history_.push_back(HistoryEntry{sn, sample});

    HeartbeatSubmessage const hb = heartbeat();
    participant_->deliver(*this, sn, sample, hb);
    return sn;
}

template<typename T>
std::uint32_t DataWriter<T>::handleAckNack(AckNackSubmessage const& ackNack)
{
    std::uint32_t resent  = 0U;
    DataReader<T>* reader = participant_->findReader(ackNack.readerId);

    for (std::uint32_t index = 0U; index < ackNack.numBits; ++index)
    {
        if (!ackNack.bit(index))
        {
            continue;
        }

        SequenceNumber const requested = ackNack.bitmapBase + index;
        HistoryEntry const* entry      = findHistory(requested);
        if ((entry != nullptr) && (reader != nullptr))
        {
            reader->onSample(requested, entry->sample);
            ++resent;
        }
        else
        {
            ++retransmitMisses_;
        }
    }

    return resent;
}

} // namespace dds
