/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <multicore/CrossCoreQueue.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <thread>

#include <gtest/gtest.h>

namespace
{

constexpr std::uint32_t ITEM_COUNT = 100000U;

struct Frame
{
    std::uint32_t id;
    std::uint8_t payload[4];
};

} // namespace

TEST(CrossCoreQueueTest, StartsEmpty)
{
    multicore::CrossCoreQueue<std::uint32_t, 4> queue;

    EXPECT_TRUE(queue.isEmpty());
    EXPECT_FALSE(queue.isFull());
    EXPECT_EQ(queue.size(), 0U);
    EXPECT_EQ(queue.capacity(), 4U);

    std::uint32_t value = 0U;
    EXPECT_FALSE(queue.pop(value));
    EXPECT_FALSE(queue.peek(value));
}

TEST(CrossCoreQueueTest, PreservesFifoOrder)
{
    multicore::CrossCoreQueue<std::uint32_t, 8> queue;

    EXPECT_TRUE(queue.push(10U));
    EXPECT_TRUE(queue.push(20U));
    EXPECT_TRUE(queue.push(30U));
    EXPECT_EQ(queue.size(), 3U);

    std::uint32_t value = 0U;
    ASSERT_TRUE(queue.peek(value));
    EXPECT_EQ(value, 10U);
    EXPECT_EQ(queue.size(), 3U); // peek does not consume

    ASSERT_TRUE(queue.pop(value));
    EXPECT_EQ(value, 10U);
    ASSERT_TRUE(queue.pop(value));
    EXPECT_EQ(value, 20U);
    ASSERT_TRUE(queue.pop(value));
    EXPECT_EQ(value, 30U);
    EXPECT_TRUE(queue.isEmpty());
}

TEST(CrossCoreQueueTest, FullAndEmptyBoundaries)
{
    multicore::CrossCoreQueue<std::uint32_t, 4> queue;

    for (std::uint32_t i = 0U; i < 4U; ++i)
    {
        EXPECT_TRUE(queue.push(i));
    }
    EXPECT_TRUE(queue.isFull());
    EXPECT_FALSE(queue.isEmpty());
    EXPECT_EQ(queue.size(), 4U);
    EXPECT_FALSE(queue.push(99U));

    std::uint32_t value = 0U;
    for (std::uint32_t i = 0U; i < 4U; ++i)
    {
        ASSERT_TRUE(queue.pop(value));
        EXPECT_EQ(value, i);
    }
    EXPECT_TRUE(queue.isEmpty());
    EXPECT_FALSE(queue.isFull());
    EXPECT_FALSE(queue.pop(value));
}

TEST(CrossCoreQueueTest, WrapsAroundAfterManyOperations)
{
    multicore::CrossCoreQueue<std::uint32_t, 8> queue;
    std::uint32_t value = 0U;

    for (std::uint32_t i = 0U; i < 1000U; ++i)
    {
        ASSERT_TRUE(queue.push(i));
        ASSERT_TRUE(queue.pop(value));
        EXPECT_EQ(value, i);
    }

    // Partially fill the queue, advance the tail, then push across the
    // wrap-around boundary of the ring buffer.
    for (std::uint32_t i = 0U; i < 6U; ++i)
    {
        ASSERT_TRUE(queue.push(i));
    }
    ASSERT_TRUE(queue.pop(value));
    EXPECT_EQ(value, 0U);
    for (std::uint32_t i = 6U; i < 9U; ++i)
    {
        ASSERT_TRUE(queue.push(i));
    }
    EXPECT_TRUE(queue.isFull());

    for (std::uint32_t i = 1U; i < 9U; ++i)
    {
        ASSERT_TRUE(queue.pop(value));
        EXPECT_EQ(value, i);
    }
    EXPECT_TRUE(queue.isEmpty());
}

TEST(CrossCoreQueueTest, ClearDropsQueuedItems)
{
    multicore::CrossCoreQueue<std::uint32_t, 4> queue;

    ASSERT_TRUE(queue.push(1U));
    ASSERT_TRUE(queue.push(2U));
    queue.clear();

    EXPECT_TRUE(queue.isEmpty());
    EXPECT_EQ(queue.size(), 0U);

    std::uint32_t value = 0U;
    EXPECT_FALSE(queue.pop(value));

    EXPECT_TRUE(queue.push(3U));
    ASSERT_TRUE(queue.pop(value));
    EXPECT_EQ(value, 3U);
}

TEST(CrossCoreQueueTest, SupportsTriviallyCopyablePayloads)
{
    multicore::CrossCoreQueue<Frame, 4> queue;

    Frame const frame{42U, {1U, 2U, 3U, 4U}};
    ASSERT_TRUE(queue.push(frame));

    Frame received{};
    ASSERT_TRUE(queue.pop(received));
    EXPECT_EQ(received.id, 42U);
    EXPECT_EQ(received.payload[0], 1U);
    EXPECT_EQ(received.payload[3], 4U);
}

TEST(CrossCoreQueueTest, SharedMemoryPlacement)
{
    using Queue  = multicore::CrossCoreQueue<std::uint32_t, 8>;
    using Layout = Queue::SharedLayout;

    alignas(Layout::alignment) std::array<std::uint8_t, Layout::size> region{};

    EXPECT_EQ(Queue::createInSharedMemory(nullptr, Layout::size), nullptr);
    EXPECT_EQ(Queue::createInSharedMemory(region.data(), Layout::size - 1U), nullptr);

    Queue* queue = Queue::createInSharedMemory(region.data(), region.size());
    ASSERT_NE(queue, nullptr);
    EXPECT_TRUE(queue->isEmpty());
    ASSERT_TRUE(queue->push(7U));

    // The second core attaches to the already initialized queue.
    Queue* attached = Queue::attachInSharedMemory(region.data(), region.size());
    ASSERT_EQ(attached, queue);
    EXPECT_EQ(attached->size(), 1U);

    std::uint32_t value = 0U;
    ASSERT_TRUE(attached->pop(value));
    EXPECT_EQ(value, 7U);
}

TEST(CrossCoreQueueTest, SharedMemoryPlacementRejectsMisalignedRegion)
{
    using Queue  = multicore::CrossCoreQueue<std::uint32_t, 8>;
    using Layout = Queue::SharedLayout;

    alignas(Layout::alignment) std::array<std::uint8_t, Layout::size + 1U> region{};

    EXPECT_EQ(Queue::createInSharedMemory(region.data() + 1U, Layout::size), nullptr);
    EXPECT_EQ(Queue::attachInSharedMemory(region.data() + 1U, Layout::size), nullptr);
}

TEST(CrossCoreQueueTest, MultiThreadedProducerConsumerReceivesEveryItemInOrder)
{
    multicore::CrossCoreQueue<std::uint32_t, 256> queue;
    std::atomic<bool> producerDone{false};

    std::thread producer(
        [&queue, &producerDone]()
        {
            for (std::uint32_t i = 0U; i < ITEM_COUNT; ++i)
            {
                while (!queue.push(i))
                {
                    std::this_thread::yield();
                }
            }
            producerDone.store(true, std::memory_order_release);
        });

    std::uint32_t receivedCount = 0U;
    std::uint32_t mismatches    = 0U;
    std::uint32_t value         = 0U;

    while (receivedCount < ITEM_COUNT)
    {
        if (queue.pop(value))
        {
            if (value != receivedCount)
            {
                ++mismatches;
            }
            ++receivedCount;
        }
        else if (producerDone.load(std::memory_order_acquire))
        {
            // Nothing else can arrive; drain what was published before the
            // producer signalled completion.
            while (queue.pop(value))
            {
                if (value != receivedCount)
                {
                    ++mismatches;
                }
                ++receivedCount;
            }
            break;
        }
        else
        {
            std::this_thread::yield();
        }
    }
    producer.join();

    EXPECT_EQ(mismatches, 0U);
    EXPECT_EQ(receivedCount, ITEM_COUNT);
    EXPECT_TRUE(queue.isEmpty());
}
