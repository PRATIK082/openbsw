/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#pragma once

#include "someip/Types.h"

#include <etl/vector.h>

#include <cstddef>
#include <cstdint>

namespace someip
{

/// An eventgroup subscription tracked for an offered service.
struct Subscription
{
    std::uint16_t eventgroupId = 0U;
    std::uint32_t ttlMs        = 0U;
    std::uint64_t expiryMs     = 0U;
    bool acknowledged          = false;
};

/// A service instance known to the registry.
struct ServiceRecord
{
    static constexpr std::size_t MAX_SUBSCRIPTIONS = 8U;

    std::uint16_t serviceId    = 0U;
    std::uint16_t instanceId   = 0U;
    std::uint8_t majorVersion  = 0U;
    std::uint32_t minorVersion = 0U;
    std::uint32_t ttlMs        = 0U;
    std::uint64_t expiryMs     = 0U;
    Ipv4Endpoint endpoint{};
    etl::vector<Subscription, MAX_SUBSCRIPTIONS> subscriptions;
};

/// Bounded service registry for offered services and their subscriptions.
/// All timestamps are caller supplied milliseconds (monotonic clock).
class ServiceRegistry
{
public:
    static constexpr std::size_t MAX_SERVICES = 16U;

    /// Offers (or refreshes) a service instance. A TTL of 0 removes it.
    Status offerService(
        std::uint16_t serviceId,
        std::uint16_t instanceId,
        std::uint8_t majorVersion,
        std::uint32_t minorVersion,
        std::uint32_t ttlMs,
        Ipv4Endpoint const& endpoint,
        std::uint64_t nowMs = 0U);

    /// \return the record or nullptr when the service is not registered.
    ServiceRecord const* findService(std::uint16_t serviceId, std::uint16_t instanceId) const;

    ServiceRecord const* lookup(std::uint16_t serviceId, std::uint16_t instanceId) const
    {
        return findService(serviceId, instanceId);
    }

    /// Adds or refreshes a subscription. A TTL of 0 removes it.
    Status subscribe(
        std::uint16_t serviceId,
        std::uint16_t instanceId,
        std::uint16_t eventgroupId,
        std::uint32_t ttlMs,
        std::uint64_t nowMs = 0U);

    /// Marks a subscription as acknowledged.
    Status
    acknowledge(std::uint16_t serviceId, std::uint16_t instanceId, std::uint16_t eventgroupId);

    Status removeService(std::uint16_t serviceId, std::uint16_t instanceId);

    /// Removes services and subscriptions whose TTL expired at \p nowMs.
    void expire(std::uint64_t nowMs);

    std::size_t size() const { return services_.size(); }

    bool empty() const { return services_.empty(); }

    void clear() { services_.clear(); }

private:
    ServiceRecord* findRecord(std::uint16_t serviceId, std::uint16_t instanceId);
    static std::uint64_t expiryTime(std::uint64_t nowMs, std::uint32_t ttlMs);

    etl::vector<ServiceRecord, MAX_SERVICES> services_;
};

} // namespace someip
