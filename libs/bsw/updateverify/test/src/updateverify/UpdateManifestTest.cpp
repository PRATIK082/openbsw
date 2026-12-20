/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <updateverify/UpdateManifest.h>

#include <cstdint>
#include <cstring>

#include <gtest/gtest.h>

namespace
{

using updateverify::HASH_SIZE;
using updateverify::MAX_SIGNATURE_SIZE;
using updateverify::UpdateManifest;

UpdateManifest makeManifest(std::uint16_t signatureLength = 32U)
{
    UpdateManifest manifest;
    manifest.targetId            = 0x12345678U;
    manifest.imageLength         = 4096U;
    manifest.antiRollbackCounter = 7U;
    manifest.signatureLength     = signatureLength;
    for (std::size_t i = 0U; i < HASH_SIZE; ++i)
    {
        manifest.imageHash[i] = static_cast<std::uint8_t>(i);
    }
    for (std::size_t i = 0U; i < signatureLength; ++i)
    {
        manifest.signature[i] = static_cast<std::uint8_t>(0xA0U + i);
    }
    return manifest;
}

std::size_t serialize(UpdateManifest const& manifest, std::uint8_t* buffer, std::size_t capacity)
{
    return manifest.serialize(buffer, capacity);
}

} // namespace

TEST(UpdateManifestTest, RoundTripsThroughSerialization)
{
    UpdateManifest const original                                        = makeManifest();
    std::uint8_t buffer[UpdateManifest::FIXED_SIZE + MAX_SIGNATURE_SIZE] = {};
    ASSERT_EQ(serialize(original, buffer, sizeof(buffer)), original.serializedSize());

    UpdateManifest parsed;
    EXPECT_EQ(parsed.parse(buffer, original.serializedSize()), UpdateManifest::ParseStatus::Ok);
    EXPECT_EQ(parsed.magic, original.magic);
    EXPECT_EQ(parsed.formatVersion, original.formatVersion);
    EXPECT_EQ(parsed.targetId, original.targetId);
    EXPECT_EQ(parsed.imageLength, original.imageLength);
    EXPECT_EQ(std::memcmp(parsed.imageHash, original.imageHash, HASH_SIZE), 0);
    EXPECT_EQ(parsed.antiRollbackCounter, original.antiRollbackCounter);
    EXPECT_EQ(parsed.signatureLength, original.signatureLength);
    EXPECT_EQ(std::memcmp(parsed.signature, original.signature, original.signatureLength), 0);
}

TEST(UpdateManifestTest, SignedRegionMatchesSerializedPrefix)
{
    UpdateManifest const manifest                                            = makeManifest();
    std::uint8_t serialized[UpdateManifest::FIXED_SIZE + MAX_SIGNATURE_SIZE] = {};
    std::uint8_t signedRegion[UpdateManifest::FIXED_SIZE]                    = {};
    ASSERT_EQ(serialize(manifest, serialized, sizeof(serialized)), manifest.serializedSize());
    ASSERT_EQ(
        manifest.serializeSignedRegion(signedRegion, sizeof(signedRegion)),
        UpdateManifest::FIXED_SIZE);
    EXPECT_EQ(std::memcmp(serialized, signedRegion, UpdateManifest::FIXED_SIZE), 0);
}

TEST(UpdateManifestTest, RejectsTruncatedInput)
{
    UpdateManifest manifest;
    std::uint8_t buffer[UpdateManifest::FIXED_SIZE + MAX_SIGNATURE_SIZE] = {};
    UpdateManifest const original                                        = makeManifest();
    ASSERT_EQ(serialize(original, buffer, sizeof(buffer)), original.serializedSize());

    EXPECT_EQ(manifest.parse(nullptr, 0U), UpdateManifest::ParseStatus::Truncated);
    EXPECT_EQ(
        manifest.parse(buffer, UpdateManifest::FIXED_SIZE - 1U),
        UpdateManifest::ParseStatus::Truncated);
}

TEST(UpdateManifestTest, RejectsInvalidMagic)
{
    UpdateManifest const original                                        = makeManifest();
    std::uint8_t buffer[UpdateManifest::FIXED_SIZE + MAX_SIGNATURE_SIZE] = {};
    ASSERT_EQ(serialize(original, buffer, sizeof(buffer)), original.serializedSize());
    buffer[0] ^= 0xFFU;

    UpdateManifest manifest;
    EXPECT_EQ(
        manifest.parse(buffer, original.serializedSize()),
        UpdateManifest::ParseStatus::InvalidMagic);
}

TEST(UpdateManifestTest, RejectsUnsupportedVersion)
{
    UpdateManifest const original                                        = makeManifest();
    std::uint8_t buffer[UpdateManifest::FIXED_SIZE + MAX_SIGNATURE_SIZE] = {};
    ASSERT_EQ(serialize(original, buffer, sizeof(buffer)), original.serializedSize());
    buffer[4] = static_cast<std::uint8_t>(UpdateManifest::FORMAT_VERSION + 1U);

    UpdateManifest manifest;
    EXPECT_EQ(
        manifest.parse(buffer, original.serializedSize()),
        UpdateManifest::ParseStatus::UnsupportedVersion);
}

TEST(UpdateManifestTest, RejectsInvalidSignatureLength)
{
    UpdateManifest const original                                             = makeManifest();
    std::uint8_t buffer[UpdateManifest::FIXED_SIZE + MAX_SIGNATURE_SIZE + 1U] = {};
    ASSERT_EQ(serialize(original, buffer, sizeof(buffer)), original.serializedSize());

    UpdateManifest manifest;
    buffer[50] = 0U;
    buffer[51] = 0U;
    EXPECT_EQ(
        manifest.parse(buffer, original.serializedSize()),
        UpdateManifest::ParseStatus::InvalidSignatureLength);

    std::uint16_t const tooLong = static_cast<std::uint16_t>(MAX_SIGNATURE_SIZE + 1U);
    buffer[50]                  = static_cast<std::uint8_t>(tooLong & 0xFFU);
    buffer[51]                  = static_cast<std::uint8_t>(tooLong >> 8U);
    EXPECT_EQ(
        manifest.parse(buffer, UpdateManifest::FIXED_SIZE + tooLong),
        UpdateManifest::ParseStatus::InvalidSignatureLength);
}

TEST(UpdateManifestTest, RejectsSizeMismatch)
{
    UpdateManifest const original                                             = makeManifest();
    std::uint8_t buffer[UpdateManifest::FIXED_SIZE + MAX_SIGNATURE_SIZE + 1U] = {};
    ASSERT_EQ(serialize(original, buffer, sizeof(buffer)), original.serializedSize());

    UpdateManifest manifest;
    EXPECT_EQ(
        manifest.parse(buffer, original.serializedSize() + 1U),
        UpdateManifest::ParseStatus::SizeMismatch);
    EXPECT_EQ(
        manifest.parse(buffer, original.serializedSize() - 1U),
        UpdateManifest::ParseStatus::SizeMismatch);
}

TEST(UpdateManifestTest, LeavesManifestUnchangedOnParseError)
{
    UpdateManifest manifest     = makeManifest();
    UpdateManifest const before = manifest;

    std::uint8_t buffer[UpdateManifest::FIXED_SIZE + MAX_SIGNATURE_SIZE] = {};
    ASSERT_EQ(serialize(before, buffer, sizeof(buffer)), before.serializedSize());
    buffer[0] ^= 0xFFU;

    EXPECT_EQ(
        manifest.parse(buffer, before.serializedSize()), UpdateManifest::ParseStatus::InvalidMagic);
    EXPECT_EQ(manifest.targetId, before.targetId);
    EXPECT_EQ(manifest.imageLength, before.imageLength);
    EXPECT_EQ(manifest.antiRollbackCounter, before.antiRollbackCounter);
    EXPECT_EQ(manifest.signatureLength, before.signatureLength);
}

TEST(UpdateManifestTest, SerializationRequiresSupportedFormatAndCapacity)
{
    UpdateManifest const manifest                                        = makeManifest();
    std::uint8_t buffer[UpdateManifest::FIXED_SIZE + MAX_SIGNATURE_SIZE] = {};

    EXPECT_EQ(serialize(manifest, buffer, manifest.serializedSize() - 1U), 0U);
    EXPECT_EQ(serialize(manifest, nullptr, sizeof(buffer)), 0U);

    UpdateManifest unsupported  = manifest;
    unsupported.signatureLength = 0U;
    EXPECT_EQ(serialize(unsupported, buffer, sizeof(buffer)), 0U);
}
