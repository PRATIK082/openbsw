/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <updateverify/HmacSignatureVerifier.h>
#include <updateverify/InMemoryRollbackCounterStorage.h>
#include <updateverify/UpdateVerifier.h>

#include <array>
#include <cstdint>
#include <cstring>

#include <gtest/gtest.h>

#include "TestHelpers.h"

namespace
{

using updateverify::HmacSignatureVerifier;
using updateverify::InMemoryRollbackCounterStorage;
using updateverify::UpdateManifest;
using updateverify::UpdateVerifier;

constexpr std::uint32_t TARGET_ID = 0x1111U;

std::array<std::uint8_t, 64> makeImage()
{
    std::array<std::uint8_t, 64> image{};
    for (std::size_t i = 0U; i < image.size(); ++i)
    {
        image[i] = static_cast<std::uint8_t>((i * 3U) + 1U);
    }
    return image;
}

std::array<std::uint8_t, 64> const IMAGE = makeImage();

class UpdateVerifierTest : public ::testing::Test
{
protected:
    UpdateVerifierTest()
    : _key(updateverify_test::importTestKey(_crypto)), _signatureVerifier(_crypto, _key)
    {
        _verifier.configure(_crypto, _signatureVerifier, _storage);
    }

    UpdateManifest signedManifest(
        std::uint32_t counter,
        std::uint32_t targetId    = TARGET_ID,
        std::uint8_t const* image = IMAGE.data(),
        std::size_t imageLength   = IMAGE.size())
    {
        return updateverify_test::makeSignedManifest(
            _crypto, _key, image, imageLength, counter, targetId);
    }

    csm::ICryptoService& _crypto = csm::SoftwareCryptoService::instance();
    csm::KeyHandle _key;
    HmacSignatureVerifier _signatureVerifier;
    InMemoryRollbackCounterStorage _storage;
    UpdateVerifier _verifier;
};

} // namespace

TEST_F(UpdateVerifierTest, AcceptsValidUpdateAndAdvancesCounter)
{
    UpdateManifest const manifest = signedManifest(1U);
    EXPECT_EQ(_verifier.verify(manifest, IMAGE.data(), IMAGE.size()), UpdateVerifier::Result::Ok);

    std::uint32_t stored = 0U;
    ASSERT_TRUE(_storage.read(stored));
    EXPECT_EQ(stored, 1U);
    EXPECT_EQ(_storage.getWriteCount(), 1U);
}

TEST_F(UpdateVerifierTest, AcceptsCounterGreaterThanStored)
{
    ASSERT_TRUE(_storage.write(5U));
    UpdateManifest const manifest = signedManifest(6U);
    EXPECT_EQ(_verifier.verify(manifest, IMAGE.data(), IMAGE.size()), UpdateVerifier::Result::Ok);
    EXPECT_EQ(_storage.getCounter(), 6U);
}

TEST_F(UpdateVerifierTest, RejectsTamperedImage)
{
    UpdateManifest const manifest      = signedManifest(1U);
    std::array<std::uint8_t, 64> image = IMAGE;
    image[10] ^= 0x01U;

    EXPECT_EQ(
        _verifier.verify(manifest, image.data(), image.size()),
        UpdateVerifier::Result::HashMismatch);
    EXPECT_EQ(_storage.getCounter(), 0U);
    EXPECT_EQ(_storage.getWriteCount(), 0U);
}

TEST_F(UpdateVerifierTest, RejectsBadSignature)
{
    UpdateManifest manifest = signedManifest(1U);
    manifest.signature[0] ^= 0x01U;

    EXPECT_EQ(
        _verifier.verify(manifest, IMAGE.data(), IMAGE.size()),
        UpdateVerifier::Result::SignatureInvalid);
    EXPECT_EQ(_storage.getCounter(), 0U);
    EXPECT_EQ(_storage.getWriteCount(), 0U);
}

TEST_F(UpdateVerifierTest, RejectsSignatureFromDifferentKey)
{
    std::uint8_t const otherKey[16]
        = {0xAAU,
           0xBBU,
           0xCCU,
           0xDDU,
           0xEEU,
           0xFFU,
           0x00U,
           0x11U,
           0x22U,
           0x33U,
           0x44U,
           0x55U,
           0x66U,
           0x77U,
           0x88U,
           0x99U};
    csm::KeyHandle const other
        = _crypto.importKey(csm::KeyType::HmacSha256, otherKey, sizeof(otherKey));
    UpdateManifest const manifest = updateverify_test::makeSignedManifest(
        _crypto, other, IMAGE.data(), IMAGE.size(), 1U, TARGET_ID);

    EXPECT_EQ(
        _verifier.verify(manifest, IMAGE.data(), IMAGE.size()),
        UpdateVerifier::Result::SignatureInvalid);
}

TEST_F(UpdateVerifierTest, SignatureCoversManifestMetadata)
{
    UpdateManifest manifest = signedManifest(1U);
    manifest.targetId += 1U;

    EXPECT_EQ(
        _verifier.verify(manifest, IMAGE.data(), IMAGE.size()),
        UpdateVerifier::Result::SignatureInvalid);
}

TEST_F(UpdateVerifierTest, RejectsRollback)
{
    ASSERT_TRUE(_storage.write(5U));

    UpdateManifest const equalCounter = signedManifest(5U);
    EXPECT_EQ(
        _verifier.verify(equalCounter, IMAGE.data(), IMAGE.size()),
        UpdateVerifier::Result::RollbackDetected);
    EXPECT_EQ(_storage.getCounter(), 5U);

    UpdateManifest const olderCounter = signedManifest(4U);
    EXPECT_EQ(
        _verifier.verify(olderCounter, IMAGE.data(), IMAGE.size()),
        UpdateVerifier::Result::RollbackDetected);
    EXPECT_EQ(_storage.getCounter(), 5U);
    EXPECT_EQ(_storage.getWriteCount(), 1U);
}

TEST_F(UpdateVerifierTest, RejectsMalformedManifest)
{
    UpdateManifest manifest = signedManifest(1U);
    manifest.formatVersion  = static_cast<std::uint16_t>(UpdateManifest::FORMAT_VERSION + 1U);
    EXPECT_EQ(
        _verifier.verify(manifest, IMAGE.data(), IMAGE.size()),
        UpdateVerifier::Result::InvalidManifest);

    manifest       = signedManifest(1U);
    manifest.magic = 0U;
    EXPECT_EQ(
        _verifier.verify(manifest, IMAGE.data(), IMAGE.size()),
        UpdateVerifier::Result::InvalidManifest);

    manifest                 = signedManifest(1U);
    manifest.signatureLength = 0U;
    EXPECT_EQ(
        _verifier.verify(manifest, IMAGE.data(), IMAGE.size()),
        UpdateVerifier::Result::InvalidManifest);

    manifest                 = signedManifest(1U);
    manifest.signatureLength = static_cast<std::uint16_t>(updateverify::MAX_SIGNATURE_SIZE + 1U);
    EXPECT_EQ(
        _verifier.verify(manifest, IMAGE.data(), IMAGE.size()),
        UpdateVerifier::Result::InvalidManifest);

    EXPECT_EQ(_storage.getWriteCount(), 0U);
}

TEST_F(UpdateVerifierTest, RejectsImageLengthMismatch)
{
    UpdateManifest manifest = signedManifest(1U);
    manifest.imageLength -= 1U;

    EXPECT_EQ(
        _verifier.verify(manifest, IMAGE.data(), IMAGE.size()),
        UpdateVerifier::Result::InvalidManifest);
}

TEST_F(UpdateVerifierTest, RejectsNullAndEmptyImage)
{
    UpdateManifest const manifest = signedManifest(1U);
    EXPECT_EQ(
        _verifier.verify(manifest, nullptr, IMAGE.size()), UpdateVerifier::Result::InvalidManifest);
    EXPECT_EQ(
        _verifier.verify(manifest, IMAGE.data(), 0U), UpdateVerifier::Result::InvalidManifest);
}

TEST_F(UpdateVerifierTest, RejectsOversizedImage)
{
    _verifier.setMaxImageSize(32U);
    UpdateManifest const manifest = signedManifest(1U);

    EXPECT_EQ(
        _verifier.verify(manifest, IMAGE.data(), IMAGE.size()),
        UpdateVerifier::Result::ImageTooLarge);
    EXPECT_EQ(_storage.getCounter(), 0U);
    EXPECT_EQ(_storage.getWriteCount(), 0U);
}

TEST_F(UpdateVerifierTest, RejectsTargetMismatch)
{
    _verifier.setExpectedTargetId(0x2222U);
    UpdateManifest const manifest = signedManifest(1U);

    EXPECT_EQ(
        _verifier.verify(manifest, IMAGE.data(), IMAGE.size()),
        UpdateVerifier::Result::TargetMismatch);

    _verifier.setExpectedTargetId(TARGET_ID);
    EXPECT_EQ(_verifier.verify(manifest, IMAGE.data(), IMAGE.size()), UpdateVerifier::Result::Ok);

    _verifier.clearExpectedTargetId();
    UpdateManifest const next = signedManifest(2U);
    EXPECT_EQ(_verifier.verify(next, IMAGE.data(), IMAGE.size()), UpdateVerifier::Result::Ok);
}

TEST_F(UpdateVerifierTest, UnconfiguredVerifierReturnsNotConfigured)
{
    UpdateVerifier unconfigured;
    UpdateManifest const manifest = signedManifest(1U);

    EXPECT_FALSE(unconfigured.isConfigured());
    EXPECT_EQ(
        unconfigured.verify(manifest, IMAGE.data(), IMAGE.size()),
        UpdateVerifier::Result::NotConfigured);
}

TEST_F(UpdateVerifierTest, CounterStorageReadFailureReturnsNotConfigured)
{
    _storage.setReadFails(true);
    UpdateManifest const manifest = signedManifest(1U);

    EXPECT_EQ(
        _verifier.verify(manifest, IMAGE.data(), IMAGE.size()),
        UpdateVerifier::Result::NotConfigured);
}

TEST_F(UpdateVerifierTest, CounterStorageWriteFailureReturnsNotConfigured)
{
    _storage.setWriteFails(true);
    UpdateManifest const manifest = signedManifest(1U);

    EXPECT_EQ(
        _verifier.verify(manifest, IMAGE.data(), IMAGE.size()),
        UpdateVerifier::Result::NotConfigured);
    EXPECT_EQ(_storage.getCounter(), 0U);
    EXPECT_EQ(_storage.getWriteCount(), 0U);

    _storage.setWriteFails(false);
    EXPECT_EQ(_verifier.verify(manifest, IMAGE.data(), IMAGE.size()), UpdateVerifier::Result::Ok);
    EXPECT_EQ(_storage.getCounter(), 1U);
}

TEST_F(UpdateVerifierTest, FakeSignatureVerifierFailureReturnsSignatureInvalid)
{
    updateverify_test::FakeSignatureVerifier fake;
    fake.result = false;
    _verifier.configure(_crypto, fake, _storage);

    UpdateManifest const manifest = signedManifest(1U);
    EXPECT_EQ(
        _verifier.verify(manifest, IMAGE.data(), IMAGE.size()),
        UpdateVerifier::Result::SignatureInvalid);
    EXPECT_EQ(fake.callCount, 1U);
}

TEST_F(UpdateVerifierTest, SignatureVerifierReceivesSignedRegion)
{
    updateverify_test::FakeSignatureVerifier fake;
    _verifier.configure(_crypto, fake, _storage);

    UpdateManifest const manifest = signedManifest(1U);
    ASSERT_EQ(_verifier.verify(manifest, IMAGE.data(), IMAGE.size()), UpdateVerifier::Result::Ok);

    std::uint8_t expected[UpdateManifest::FIXED_SIZE] = {};
    ASSERT_EQ(
        manifest.serializeSignedRegion(expected, sizeof(expected)), UpdateManifest::FIXED_SIZE);
    EXPECT_EQ(fake.lastDataLength, UpdateManifest::FIXED_SIZE);
    EXPECT_EQ(fake.lastSignatureLength, manifest.signatureLength);
    EXPECT_EQ(std::memcmp(fake.lastData, expected, sizeof(expected)), 0);
}
