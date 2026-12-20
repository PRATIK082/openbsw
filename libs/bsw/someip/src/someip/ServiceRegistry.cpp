/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include "someip/ServiceRegistry.h"

#include <limits>

namespace someip
{

std::uint64_t ServiceRegistry::expiryTime(std::uint64_t const nowMs, std::uint32_t const ttlMs)
{
    if (nowMs > (std::numeric_limits<std::uint64_t>::max() - ttlMs))
    {
        return std::numeric_limits<std::uint64_t>::max();
    }
    return nowMs + ttlMs;
}

ServiceRecord*
ServiceRegistry::findRecord(std::uint16_t const serviceId, std::uint16_t const instanceId)
{
    for (ServiceRecord& record : services_)
    {
        if ((record.serviceId == serviceId) && (record.instanceId == instanceId))
        {
            return &record;
        }
    }
    return nullptr;
}

ServiceRecord const*
ServiceRegistry::findService(std::uint16_t const serviceId, std::uint16_t const instanceId) const
{
    for (ServiceRecord const& record : services_)
    {
        if ((record.serviceId == serviceId) && (record.instanceId == instanceId))
        {
            return &record;
        }
    }
    return nullptr;
}

Status ServiceRegistry::offerService(
    std::uint16_t const serviceId,
    std::uint16_t const instanceId,
    std::uint8_t const majorVersion,
    std::uint32_t const minorVersion,
    std::uint32_t const ttlMs,
    Ipv4Endpoint const& endpoint,
    std::uint64_t const nowMs)
{
    if (ttlMs == 0U)
    {
        removeService(serviceId, instanceId);
        return Status::Ok;
    }

    ServiceRecord* record = findRecord(serviceId, instanceId);
    if (record == nullptr)
    {
        if (services_.size() >= MAX_SERVICES)
        {
            return Status::CapacityExceeded;
        }
        services_.push_back(ServiceRecord{});
        record             = &services_.back();
        record->serviceId  = serviceId;
        record->instanceId = instanceId;
    }

    record->majorVersion = majorVersion;
    record->minorVersion = minorVersion;
    record->ttlMs        = ttlMs;
    record->expiryMs     = expiryTime(nowMs, ttlMs);
    record->endpoint     = endpoint;
    return Status::Ok;
}

Status ServiceRegistry::subscribe(
    std::uint16_t const serviceId,
    std::uint16_t const instanceId,
    std::uint16_t const eventgroupId,
    std::uint32_t const ttlMs,
    std::uint64_t const nowMs)
{
    ServiceRecord* record = findRecord(serviceId, instanceId);
    if (record == nullptr)
    {
        return Status::NotFound;
    }

    for (Subscription& subscription : record->subscriptions)
    {
        if (subscription.eventgroupId == eventgroupId)
        {
            if (ttlMs == 0U)
            {
                // Remove by overwriting with the last element.
                subscription = record->subscriptions.back();
                record->subscriptions.pop_back();
            }
            else
            {
                subscription.ttlMs        = ttlMs;
                subscription.expiryMs     = expiryTime(nowMs, ttlMs);
                subscription.acknowledged = false;
            }
            return Status::Ok;
        }
    }

    if (ttlMs == 0U)
    {
        return Status::NotFound;
    }
    if (record->subscriptions.size() >= ServiceRecord::MAX_SUBSCRIPTIONS)
    {
        return Status::CapacityExceeded;
    }

    Subscription subscription;
    subscription.eventgroupId = eventgroupId;
    subscription.ttlMs        = ttlMs;
    subscription.expiryMs     = expiryTime(nowMs, ttlMs);
    record->subscriptions.push_back(subscription);
    return Status::Ok;
}

Status ServiceRegistry::acknowledge(
    std::uint16_t const serviceId, std::uint16_t const instanceId, std::uint16_t const eventgroupId)
{
    ServiceRecord* record = findRecord(serviceId, instanceId);
    if (record == nullptr)
    {
        return Status::NotFound;
    }
    for (Subscription& subscription : record->subscriptions)
    {
        if (subscription.eventgroupId == eventgroupId)
        {
            subscription.acknowledged = true;
            return Status::Ok;
        }
    }
    return Status::NotFound;
}

Status ServiceRegistry::removeService(std::uint16_t const serviceId, std::uint16_t const instanceId)
{
    for (auto it = services_.begin(); it != services_.end(); ++it)
    {
        if ((it->serviceId == serviceId) && (it->instanceId == instanceId))
        {
            services_.erase(it);
            return Status::Ok;
        }
    }
    return Status::NotFound;
}

void ServiceRegistry::expire(std::uint64_t const nowMs)
{
    for (std::size_t i = 0U; i < services_.size();)
    {
        ServiceRecord& record = services_[i];

        for (std::size_t j = 0U; j < record.subscriptions.size();)
        {
            Subscription const& subscription = record.subscriptions[j];
            if ((subscription.ttlMs == 0U) || (subscription.expiryMs <= nowMs))
            {
                record.subscriptions.erase(record.subscriptions.begin() + j);
            }
            else
            {
                ++j;
            }
        }

        if ((record.ttlMs == 0U) || (record.expiryMs <= nowMs))
        {
            services_.erase(services_.begin() + i);
        }
        else
        {
            ++i;
        }
    }
}

} // namespace someip
