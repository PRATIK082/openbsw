/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <certmanager/CertificateManager.h>

#include <gtest/gtest.h>

namespace
{

using namespace certmanager;

class FakeSignatureVerifier : public ISignatureVerifier
{
public:
    bool verify(Certificate const&, Certificate const&) override
    {
        ++calls;
        return result;
    }

    bool result{true};
    size_t calls{0U};
};

class CertificateManagerTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        addCertificate(1U, CertificateType::Root, 0U, 10U, 0U, 10000U);
        addCertificate(2U, CertificateType::Intermediate, 10U, 20U, 0U, 10000U);
        addCertificate(3U, CertificateType::Leaf, 20U, 30U, 1000U, 5000U);
    }

    void addCertificate(
        uint16_t id,
        CertificateType type,
        uint16_t issuerId,
        uint16_t subjectId,
        uint64_t notBeforeMs,
        uint64_t notAfterMs)
    {
        CertificateInfo info;
        info.id          = id;
        info.type        = type;
        info.issuerId    = issuerId;
        info.subjectId   = subjectId;
        info.serial      = id;
        info.notBeforeMs = notBeforeMs;
        info.notAfterMs  = notAfterMs;
        uint8_t data[8]  = {0x01U, 0x02U, 0x03U, 0x04U, 0x05U, 0x06U, 0x07U, 0x08U};
        ASSERT_EQ(store.addCertificate(info, data, sizeof(data)), Result::Ok);
    }

    CertificateStore store;
    FakeSignatureVerifier verifier;
    CertificateManager manager{store, verifier};
};

TEST_F(CertificateManagerTest, BuildChainFromLeafToRoot)
{
    CertificateChain chain;
    ASSERT_EQ(manager.buildChain(3U, chain), Result::Ok);
    ASSERT_EQ(chain.size(), 3U);
    EXPECT_EQ(chain[0], 3U);
    EXPECT_EQ(chain[1], 2U);
    EXPECT_EQ(chain[2], 1U);
}

TEST_F(CertificateManagerTest, BuildChainBufferTooSmall)
{
    uint16_t buffer[1] = {};
    size_t length      = 0U;
    EXPECT_EQ(manager.buildChain(3U, buffer, 1U, length), Result::BufferTooSmall);
    EXPECT_EQ(length, 1U);
    EXPECT_EQ(buffer[0], 3U);
}

TEST_F(CertificateManagerTest, BuildChainUnknownLeaf)
{
    CertificateChain chain;
    EXPECT_EQ(manager.buildChain(99U, chain), Result::NotFound);
    EXPECT_TRUE(chain.empty());
}

TEST_F(CertificateManagerTest, BuildChainMissingIntermediate)
{
    ASSERT_EQ(store.removeCertificate(2U), Result::Ok);
    CertificateChain chain;
    EXPECT_EQ(manager.buildChain(3U, chain), Result::ChainIncomplete);
}

TEST_F(CertificateManagerTest, BuildChainDetectsCycle)
{
    addCertificate(4U, CertificateType::Intermediate, 50U, 40U, 0U, 10000U);
    addCertificate(5U, CertificateType::Intermediate, 40U, 50U, 0U, 10000U);

    CertificateChain chain;
    EXPECT_EQ(manager.buildChain(4U, chain), Result::ChainIncomplete);
}

TEST_F(CertificateManagerTest, BuildChainWithoutRoot)
{
    ASSERT_EQ(store.removeCertificate(2U), Result::Ok);
    addCertificate(6U, CertificateType::Intermediate, 0U, 20U, 0U, 10000U);

    CertificateChain chain;
    EXPECT_EQ(manager.buildChain(3U, chain), Result::ChainIncomplete);
}

TEST_F(CertificateManagerTest, ValidateChainOk)
{
    ASSERT_EQ(manager.addTrustedRoot(1U), Result::Ok);
    EXPECT_EQ(manager.validateChain(3U, 2000U), Result::Ok);
    EXPECT_EQ(verifier.calls, 2U);
}

TEST_F(CertificateManagerTest, ValidateChainNotFound)
{
    EXPECT_EQ(manager.validateChain(99U, 2000U), Result::NotFound);
}

TEST_F(CertificateManagerTest, ValidateChainUntrustedRoot)
{
    EXPECT_EQ(manager.validateChain(3U, 2000U), Result::UntrustedRoot);

    ASSERT_EQ(manager.addTrustedRoot(1U), Result::Ok);
    EXPECT_EQ(manager.validateChain(3U, 2000U), Result::Ok);
}

TEST_F(CertificateManagerTest, ValidateChainExpired)
{
    ASSERT_EQ(manager.addTrustedRoot(1U), Result::Ok);
    EXPECT_EQ(manager.validateChain(3U, 6000U), Result::Expired);
}

TEST_F(CertificateManagerTest, ValidateChainNotYetValid)
{
    ASSERT_EQ(manager.addTrustedRoot(1U), Result::Ok);
    EXPECT_EQ(manager.validateChain(3U, 500U), Result::NotYetValid);
}

TEST_F(CertificateManagerTest, ValidateChainRevoked)
{
    ASSERT_EQ(manager.addTrustedRoot(1U), Result::Ok);
    ASSERT_EQ(manager.revoke(2U, RevocationReason::KeyCompromise), Result::Ok);

    EXPECT_TRUE(manager.isRevoked(2U));
    EXPECT_EQ(manager.validateChain(3U, 2000U), Result::Revoked);
}

TEST_F(CertificateManagerTest, ValidateChainSignatureInvalid)
{
    ASSERT_EQ(manager.addTrustedRoot(1U), Result::Ok);
    verifier.result = false;
    EXPECT_EQ(manager.validateChain(3U, 2000U), Result::SignatureInvalid);
    EXPECT_EQ(verifier.calls, 1U);
}

TEST_F(CertificateManagerTest, ValidateSingleTrustedRoot)
{
    addCertificate(10U, CertificateType::Root, 0U, 100U, 0U, 10000U);
    ASSERT_EQ(manager.addTrustedRoot(10U), Result::Ok);

    EXPECT_EQ(manager.validateChain(10U, 2000U), Result::Ok);
    EXPECT_EQ(verifier.calls, 0U);
}

TEST_F(CertificateManagerTest, CheckValidityBoundaries)
{
    EXPECT_EQ(manager.checkValidity(99U, 2000U), Result::NotFound);
    EXPECT_EQ(manager.checkValidity(3U, 999U), Result::NotYetValid);
    EXPECT_EQ(manager.checkValidity(3U, 1000U), Result::Ok);
    EXPECT_EQ(manager.checkValidity(3U, 5000U), Result::Ok);
    EXPECT_EQ(manager.checkValidity(3U, 5001U), Result::Expired);
}

TEST_F(CertificateManagerTest, RevocationManagement)
{
    EXPECT_EQ(manager.revoke(99U, RevocationReason::Unspecified), Result::NotFound);
    EXPECT_EQ(manager.revoke(3U, RevocationReason::Superseded), Result::Ok);
    EXPECT_EQ(manager.revoke(3U, RevocationReason::Superseded), Result::AlreadyExists);
    EXPECT_EQ(manager.revocationCount(), 1U);

    manager.clearRevocations();
    EXPECT_FALSE(manager.isRevoked(3U));
    EXPECT_EQ(manager.revocationCount(), 0U);
}

TEST_F(CertificateManagerTest, TrustedRootManagement)
{
    EXPECT_EQ(manager.addTrustedRoot(99U), Result::NotFound);
    EXPECT_EQ(manager.addTrustedRoot(1U), Result::Ok);
    EXPECT_EQ(manager.addTrustedRoot(1U), Result::AlreadyExists);
    EXPECT_TRUE(manager.isTrustedRoot(1U));
    EXPECT_EQ(manager.trustedRootCount(), 1U);

    EXPECT_EQ(manager.removeTrustedRoot(1U), Result::Ok);
    EXPECT_FALSE(manager.isTrustedRoot(1U));
    EXPECT_EQ(manager.removeTrustedRoot(1U), Result::NotFound);

    ASSERT_EQ(manager.addTrustedRoot(1U), Result::Ok);
    manager.clearTrustedRoots();
    EXPECT_EQ(manager.trustedRootCount(), 0U);
}

} // namespace
