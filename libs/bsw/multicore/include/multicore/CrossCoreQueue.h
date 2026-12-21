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
 * \ingroup multicore
 * \req SYS-MW-007 Lock-free SPSC cross-core queue.
 * \trace TEST: CrossCoreQueueTest (libs/bsw/multicore/test)
 */

#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <new>
#include <type_traits>

namespace multicore
{

/// Lock-free single-producer/single-consumer queue for communication between
/// two cores.
///
/// Exactly one core may act as producer (calls push()) and exactly one core
/// may act as consumer (calls pop()/peek()). The free-running head and tail
/// indices disambiguate full and empty: the queue is empty when both indices
/// are equal and full when their difference equals the capacity. Unsigned
/// arithmetic makes the indices wrap around safely.
///
/// The queue can live in a shared memory region (see SharedLayout,
/// createInSharedMemory() and attachInSharedMemory()).
///
/// \note On embedded targets the platform must ensure that:
/// - std::atomic<std::uint32_t> is lock-free (asserted below),
/// - the queue is placed in memory shared between the cores, with the
///   required cache coherency or cache maintenance,
/// - both cores map the shared region at the same address.
///
/// \tparam T payload type, must be trivially copyable.
/// \tparam N capacity, must be a power of two.
template<typename T, std::size_t N>
class CrossCoreQueue
{
public:
    using ValueType = T;
    using IndexType = std::uint32_t;

    static_assert(
        std::is_trivially_copyable<T>::value, "CrossCoreQueue requires a trivially copyable T");
    static_assert(N > 0U, "CrossCoreQueue capacity must be at least 1");
    static_assert((N & (N - 1U)) == 0U, "CrossCoreQueue capacity must be a power of two");
    static_assert(
        N <= (std::size_t{1} << 31U), "CrossCoreQueue capacity must not exceed 2^31 elements");
    static_assert(
        std::atomic<IndexType>::is_always_lock_free,
        "CrossCoreQueue requires lock-free 32-bit atomics on the target");

    CrossCoreQueue() noexcept = default;

    /// Append an item. Returns false if the queue is full.
    bool push(T const& item) noexcept;

    /// Remove the oldest item. Returns false if the queue is empty.
    bool pop(T& item) noexcept;

    /// Read the oldest item without removing it. Returns false if empty.
    bool peek(T& item) const noexcept;

    bool isEmpty() const noexcept;
    bool isFull() const noexcept;
    std::size_t size() const noexcept;

    static constexpr std::size_t capacity() noexcept { return N; }

    /// Drop all queued items by resetting both indices.
    /// \note Not thread-safe: only call while producer and consumer are idle.
    void clear() noexcept;

    /// Memory footprint of a queue, for reserving a shared memory region.
    struct SharedLayout
    {
        static constexpr std::size_t size      = sizeof(CrossCoreQueue<T, N>);
        static constexpr std::size_t alignment = alignof(CrossCoreQueue<T, N>);
    };

    /// Construct a queue in a caller-provided shared memory region.
    /// Only the primary core may call this; the secondary core must use
    /// attachInSharedMemory() instead so the indices are not re-initialized.
    /// Returns nullptr if the region is null, too small or misaligned.
    static CrossCoreQueue* createInSharedMemory(void* region, std::size_t regionSize) noexcept;

    /// Access a queue that was already constructed in a shared memory region
    /// by the other core, without re-initializing it. Returns nullptr if the
    /// region is null, too small or misaligned.
    static CrossCoreQueue* attachInSharedMemory(void* region, std::size_t regionSize) noexcept;

private:
    static constexpr IndexType MASK = static_cast<IndexType>(N - 1U);

    // The producer writes head_, the consumer writes tail_. The indices are
    // separated to avoid false sharing on cached architectures.
    alignas(64) std::atomic<IndexType> head_{0U};
    alignas(64) std::atomic<IndexType> tail_{0U};

    // Raw storage: items are copied in and out, never constructed in place.
    alignas(T) unsigned char storage_[N * sizeof(T)]{};
};

template<typename T, std::size_t N>
bool CrossCoreQueue<T, N>::push(T const& item) noexcept
{
    IndexType const head = head_.load(std::memory_order_relaxed);
    IndexType const tail = tail_.load(std::memory_order_acquire);
    if ((head - tail) >= static_cast<IndexType>(N))
    {
        return false;
    }

    std::memcpy(&storage_[(head & MASK) * sizeof(T)], &item, sizeof(T));
    head_.store(static_cast<IndexType>(head + 1U), std::memory_order_release);
    return true;
}

template<typename T, std::size_t N>
bool CrossCoreQueue<T, N>::pop(T& item) noexcept
{
    IndexType const tail = tail_.load(std::memory_order_relaxed);
    IndexType const head = head_.load(std::memory_order_acquire);
    if (head == tail)
    {
        return false;
    }

    std::memcpy(&item, &storage_[(tail & MASK) * sizeof(T)], sizeof(T));
    tail_.store(static_cast<IndexType>(tail + 1U), std::memory_order_release);
    return true;
}

template<typename T, std::size_t N>
bool CrossCoreQueue<T, N>::peek(T& item) const noexcept
{
    IndexType const tail = tail_.load(std::memory_order_relaxed);
    IndexType const head = head_.load(std::memory_order_acquire);
    if (head == tail)
    {
        return false;
    }

    std::memcpy(&item, &storage_[(tail & MASK) * sizeof(T)], sizeof(T));
    return true;
}

template<typename T, std::size_t N>
bool CrossCoreQueue<T, N>::isEmpty() const noexcept
{
    return head_.load(std::memory_order_acquire) == tail_.load(std::memory_order_acquire);
}

template<typename T, std::size_t N>
bool CrossCoreQueue<T, N>::isFull() const noexcept
{
    IndexType const head = head_.load(std::memory_order_acquire);
    IndexType const tail = tail_.load(std::memory_order_acquire);
    return (head - tail) >= static_cast<IndexType>(N);
}

template<typename T, std::size_t N>
std::size_t CrossCoreQueue<T, N>::size() const noexcept
{
    IndexType const head = head_.load(std::memory_order_acquire);
    IndexType const tail = tail_.load(std::memory_order_acquire);
    return static_cast<std::size_t>(head - tail);
}

template<typename T, std::size_t N>
void CrossCoreQueue<T, N>::clear() noexcept
{
    head_.store(0U, std::memory_order_relaxed);
    tail_.store(0U, std::memory_order_relaxed);
}

template<typename T, std::size_t N>
CrossCoreQueue<T, N>*
CrossCoreQueue<T, N>::createInSharedMemory(void* region, std::size_t regionSize) noexcept
{
    static_assert(
        std::is_trivially_destructible<CrossCoreQueue>::value,
        "CrossCoreQueue must be trivially destructible to live in shared memory");

    if ((region == nullptr) || (regionSize < sizeof(CrossCoreQueue)))
    {
        return nullptr;
    }
    if ((reinterpret_cast<std::uintptr_t>(region) % alignof(CrossCoreQueue)) != 0U)
    {
        return nullptr;
    }
    return new (region) CrossCoreQueue();
}

template<typename T, std::size_t N>
CrossCoreQueue<T, N>*
CrossCoreQueue<T, N>::attachInSharedMemory(void* region, std::size_t regionSize) noexcept
{
    if ((region == nullptr) || (regionSize < sizeof(CrossCoreQueue)))
    {
        return nullptr;
    }
    if ((reinterpret_cast<std::uintptr_t>(region) % alignof(CrossCoreQueue)) != 0U)
    {
        return nullptr;
    }
    return reinterpret_cast<CrossCoreQueue*>(region);
}

} // namespace multicore
