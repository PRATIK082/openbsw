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

#include <gtest/gtest.h>

#include <cstdint>

namespace
{

someip::Ipv4Endpoint makeEndpoint(std::uint8_t const lastOctet, std::uint16_t const port)
{
    someip::Ipv4Endpoint endpoint;
    endpoint.address    = {10U, 0U, 0U, lastOctet};
    endpoint.l4Protocol = someip::L4_PROTOCOL_UDP;
    endpoint.port       = port;
    return endpoint;
}

} // namespace

TEST(SomeIpServiceRegistryTest, OfferAndFind)
{
    someip::ServiceRegistry registry;
    EXPECT_TRUE(registry.empty());

    someip::Ipv4Endpoint const endpoint = makeEndpoint(1U, 30490U);
    ASSERT_EQ(registry.offerService(0x1234U, 0x0001U, 1U, 2U, 1000U, endpoint), someip::Status::Ok);
    EXPECT_EQ(registry.size(), 1U);

    someip::ServiceRecord const* record = registry.findService(0x1234U, 0x0001U);
    ASSERT_NE(record, nullptr);
    EXPECT_EQ(record->serviceId, 0x1234U);
    EXPECT_EQ(record->instanceId, 0x0001U);
    EXPECT_EQ(record->majorVersion, 1U);
    EXPECT_EQ(record->minorVersion, 2U);
    EXPECT_EQ(record->ttlMs, 1000U);
    EXPECT_EQ(record->endpoint, endpoint);
    EXPECT_EQ(registry.lookup(0x1234U, 0x0001U), record);

    EXPECT_EQ(registry.findService(0x1234U, 0x0002U), nullptr);
    EXPECT_EQ(registry.findService(0x4321U, 0x0001U), nullptr);
}

TEST(SomeIpServiceRegistryTest, OfferRefreshesExistingService)
{
    someip::ServiceRegistry registry;
    ASSERT_EQ(
        registry.offerService(1U, 2U, 1U, 0U, 100U, makeEndpoint(1U, 1000U), 0U),
        someip::Status::Ok);
    ASSERT_EQ(
        registry.offerService(1U, 2U, 3U, 4U, 200U, makeEndpoint(2U, 2000U), 50U),
        someip::Status::Ok);

    EXPECT_EQ(registry.size(), 1U);
    someip::ServiceRecord const* record = registry.findService(1U, 2U);
    ASSERT_NE(record, nullptr);
    EXPECT_EQ(record->majorVersion, 3U);
    EXPECT_EQ(record->minorVersion, 4U);
    EXPECT_EQ(record->ttlMs, 200U);
    EXPECT_EQ(record->endpoint, makeEndpoint(2U, 2000U));

    registry.expire(249U);
    EXPECT_EQ(registry.size(), 1U);
    registry.expire(250U);
    EXPECT_EQ(registry.size(), 0U);
}

TEST(SomeIpServiceRegistryTest, OfferWithZeroTtlRemovesService)
{
    someip::ServiceRegistry registry;
    ASSERT_EQ(
        registry.offerService(1U, 2U, 1U, 0U, 100U, makeEndpoint(1U, 1000U)), someip::Status::Ok);
    ASSERT_EQ(
        registry.offerService(1U, 2U, 1U, 0U, 0U, makeEndpoint(1U, 1000U)), someip::Status::Ok);
    EXPECT_TRUE(registry.empty());
    EXPECT_EQ(
        registry.offerService(1U, 2U, 1U, 0U, 0U, makeEndpoint(1U, 1000U)), someip::Status::Ok);
}

TEST(SomeIpServiceRegistryTest, CapacityIsBounded)
{
    someip::ServiceRegistry registry;
    for (std::size_t i = 0U; i < someip::ServiceRegistry::MAX_SERVICES; ++i)
    {
        ASSERT_EQ(
            registry.offerService(
                static_cast<std::uint16_t>(i),
                static_cast<std::uint16_t>(i),
                1U,
                0U,
                100U,
                makeEndpoint(1U, 1000U)),
            someip::Status::Ok);
    }
    EXPECT_EQ(
        registry.offerService(0xFFFFU, 0xFFFFU, 1U, 0U, 100U, makeEndpoint(1U, 1000U)),
        someip::Status::CapacityExceeded);
    EXPECT_EQ(registry.size(), someip::ServiceRegistry::MAX_SERVICES);
}

TEST(SomeIpServiceRegistryTest, RemoveService)
{
    someip::ServiceRegistry registry;
    ASSERT_EQ(
        registry.offerService(1U, 2U, 1U, 0U, 100U, makeEndpoint(1U, 1000U)), someip::Status::Ok);

    EXPECT_EQ(registry.removeService(1U, 2U), someip::Status::Ok);
    EXPECT_TRUE(registry.empty());
    EXPECT_EQ(registry.removeService(1U, 2U), someip::Status::NotFound);
}

TEST(SomeIpServiceRegistryTest, SubscribeAndAcknowledge)
{
    someip::ServiceRegistry registry;
    ASSERT_EQ(
        registry.offerService(1U, 2U, 1U, 0U, 1000U, makeEndpoint(1U, 1000U), 0U),
        someip::Status::Ok);

    ASSERT_EQ(registry.subscribe(1U, 2U, 0x0010U, 200U, 100U), someip::Status::Ok);
    someip::ServiceRecord const* record = registry.findService(1U, 2U);
    ASSERT_NE(record, nullptr);
    ASSERT_EQ(record->subscriptions.size(), 1U);
    EXPECT_EQ(record->subscriptions[0].eventgroupId, 0x0010U);
    EXPECT_EQ(record->subscriptions[0].ttlMs, 200U);
    EXPECT_FALSE(record->subscriptions[0].acknowledged);

    EXPECT_EQ(registry.acknowledge(1U, 2U, 0x0010U), someip::Status::Ok);
    record = registry.findService(1U, 2U);
    ASSERT_NE(record, nullptr);
    EXPECT_TRUE(record->subscriptions[0].acknowledged);

    // Refreshing a subscription clears the acknowledgement.
    ASSERT_EQ(registry.subscribe(1U, 2U, 0x0010U, 300U, 150U), someip::Status::Ok);
    record = registry.findService(1U, 2U);
    ASSERT_NE(record, nullptr);
    ASSERT_EQ(record->subscriptions.size(), 1U);
    EXPECT_EQ(record->subscriptions[0].ttlMs, 300U);
    EXPECT_FALSE(record->subscriptions[0].acknowledged);
}

TEST(SomeIpServiceRegistryTest, SubscribeUnknownServiceFails)
{
    someip::ServiceRegistry registry;
    EXPECT_EQ(registry.subscribe(1U, 2U, 3U, 100U), someip::Status::NotFound);
    EXPECT_EQ(registry.acknowledge(1U, 2U, 3U), someip::Status::NotFound);
}

TEST(SomeIpServiceRegistryTest, AcknowledgeUnknownEventgroupFails)
{
    someip::ServiceRegistry registry;
    ASSERT_EQ(
        registry.offerService(1U, 2U, 1U, 0U, 100U, makeEndpoint(1U, 1000U)), someip::Status::Ok);
    EXPECT_EQ(registry.acknowledge(1U, 2U, 0x0010U), someip::Status::NotFound);
}

TEST(SomeIpServiceRegistryTest, SubscriptionCapacityIsBounded)
{
    someip::ServiceRegistry registry;
    ASSERT_EQ(
        registry.offerService(1U, 2U, 1U, 0U, 100U, makeEndpoint(1U, 1000U)), someip::Status::Ok);
    for (std::size_t i = 0U; i < someip::ServiceRecord::MAX_SUBSCRIPTIONS; ++i)
    {
        ASSERT_EQ(
            registry.subscribe(1U, 2U, static_cast<std::uint16_t>(i), 100U), someip::Status::Ok);
    }
    EXPECT_EQ(registry.subscribe(1U, 2U, 0xFFFFU, 100U), someip::Status::CapacityExceeded);
}

TEST(SomeIpServiceRegistryTest, ZeroTtlRemovesSubscription)
{
    someip::ServiceRegistry registry;
    ASSERT_EQ(
        registry.offerService(1U, 2U, 1U, 0U, 100U, makeEndpoint(1U, 1000U)), someip::Status::Ok);
    ASSERT_EQ(registry.subscribe(1U, 2U, 0x0010U, 100U), someip::Status::Ok);

    EXPECT_EQ(registry.subscribe(1U, 2U, 0x0010U, 0U), someip::Status::Ok);
    someip::ServiceRecord const* record = registry.findService(1U, 2U);
    ASSERT_NE(record, nullptr);
    EXPECT_TRUE(record->subscriptions.empty());

    EXPECT_EQ(registry.subscribe(1U, 2U, 0x0010U, 0U), someip::Status::NotFound);
}

TEST(SomeIpServiceRegistryTest, ExpireRemovesSubscriptionsAndServices)
{
    someip::ServiceRegistry registry;
    ASSERT_EQ(
        registry.offerService(1U, 2U, 1U, 0U, 1000U, makeEndpoint(1U, 1000U), 0U),
        someip::Status::Ok);
    ASSERT_EQ(registry.subscribe(1U, 2U, 0x0010U, 100U, 0U), someip::Status::Ok);
    ASSERT_EQ(registry.subscribe(1U, 2U, 0x0020U, 500U, 0U), someip::Status::Ok);

    registry.expire(99U);
    someip::ServiceRecord const* record = registry.findService(1U, 2U);
    ASSERT_NE(record, nullptr);
    EXPECT_EQ(record->subscriptions.size(), 2U);

    registry.expire(100U);
    record = registry.findService(1U, 2U);
    ASSERT_NE(record, nullptr);
    ASSERT_EQ(record->subscriptions.size(), 1U);
    EXPECT_EQ(record->subscriptions[0].eventgroupId, 0x0020U);

    registry.expire(1000U);
    EXPECT_TRUE(registry.empty());
}

TEST(SomeIpServiceRegistryTest, ClearRemovesEverything)
{
    someip::ServiceRegistry registry;
    ASSERT_EQ(
        registry.offerService(1U, 2U, 1U, 0U, 100U, makeEndpoint(1U, 1000U)), someip::Status::Ok);
    registry.clear();
    EXPECT_TRUE(registry.empty());
    EXPECT_EQ(registry.findService(1U, 2U), nullptr);
}
