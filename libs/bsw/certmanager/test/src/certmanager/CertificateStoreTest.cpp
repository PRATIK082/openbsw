/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <certmanager/CertificateStore.h>

#include <gtest/gtest.h>

namespace
{

using namespace certmanager;

Certificate makeCertificate(
    uint16_t id, CertificateType type, uint16_t issuerId, uint16_t subjectId, uint8_t fill = 0xAAU)
{
    Certificate certificate;
    certificate.info.id        = id;
    certificate.info.type      = type;
    certificate.info.issuerId  = issuerId;
    certificate.info.subjectId = subjectId;
    certificate.info.serial    = id;
    certificate.der.resize(16U);
    for (auto& byte : certificate.der)
    {
        byte = fill;
    }
    return certificate;
}

TEST(CertificateStoreTest, AddAndGet)
{
    CertificateStore store;
    Certificate const certificate = makeCertificate(1U, CertificateType::Root, 0U, 10U);

    EXPECT_EQ(store.addCertificate(certificate), Result::Ok);

    Certificate const* stored = store.getCertificate(1U);
    ASSERT_NE(stored, nullptr);
    EXPECT_EQ(stored->info.id, 1U);
    EXPECT_EQ(stored->info.type, CertificateType::Root);
    EXPECT_EQ(stored->info.subjectId, 10U);
    ASSERT_EQ(stored->der.size(), 16U);
    EXPECT_EQ(stored->der[0], 0xAAU);
}

TEST(CertificateStoreTest, GetUnknownReturnsNullptr)
{
    CertificateStore store;
    EXPECT_EQ(store.getCertificate(42U), nullptr);
}

TEST(CertificateStoreTest, AddRejectsZeroId)
{
    CertificateStore store;
    EXPECT_EQ(
        store.addCertificate(makeCertificate(0U, CertificateType::Leaf, 1U, 2U)),
        Result::InvalidArgument);
    EXPECT_TRUE(store.empty());
}

TEST(CertificateStoreTest, AddRejectsEmptyData)
{
    CertificateStore store;
    Certificate certificate = makeCertificate(1U, CertificateType::Leaf, 1U, 2U);
    certificate.der.clear();
    EXPECT_EQ(store.addCertificate(certificate), Result::InvalidArgument);
    EXPECT_TRUE(store.empty());
}

TEST(CertificateStoreTest, AddRejectsDuplicateId)
{
    CertificateStore store;
    ASSERT_EQ(
        store.addCertificate(makeCertificate(1U, CertificateType::Root, 0U, 10U)), Result::Ok);
    EXPECT_EQ(
        store.addCertificate(makeCertificate(1U, CertificateType::Leaf, 10U, 20U)),
        Result::AlreadyExists);
    EXPECT_EQ(store.count(), 1U);
}

TEST(CertificateStoreTest, AddRejectsDuplicateSubjectId)
{
    CertificateStore store;
    ASSERT_EQ(
        store.addCertificate(makeCertificate(1U, CertificateType::Root, 0U, 10U)), Result::Ok);
    EXPECT_EQ(
        store.addCertificate(makeCertificate(2U, CertificateType::Intermediate, 10U, 10U)),
        Result::AlreadyExists);
    EXPECT_EQ(store.count(), 1U);
}

TEST(CertificateStoreTest, AddRejectsWhenFull)
{
    CertificateStore store;
    for (uint16_t i = 1U; i <= MAX_CERTIFICATES; ++i)
    {
        ASSERT_EQ(
            store.addCertificate(
                makeCertificate(i, CertificateType::Leaf, 0U, static_cast<uint16_t>(100U + i))),
            Result::Ok);
    }
    EXPECT_EQ(
        store.addCertificate(makeCertificate(
            static_cast<uint16_t>(MAX_CERTIFICATES + 1U), CertificateType::Leaf, 0U, 200U)),
        Result::Full);
    EXPECT_EQ(store.count(), MAX_CERTIFICATES);
}

TEST(CertificateStoreTest, RemoveCertificate)
{
    CertificateStore store;
    ASSERT_EQ(store.addCertificate(makeCertificate(1U, CertificateType::Leaf, 1U, 2U)), Result::Ok);

    EXPECT_EQ(store.removeCertificate(1U), Result::Ok);
    EXPECT_EQ(store.getCertificate(1U), nullptr);
    EXPECT_TRUE(store.empty());
    EXPECT_EQ(store.removeCertificate(1U), Result::NotFound);
}

TEST(CertificateStoreTest, FindByType)
{
    CertificateStore store;
    ASSERT_EQ(
        store.addCertificate(makeCertificate(1U, CertificateType::Root, 0U, 10U)), Result::Ok);
    ASSERT_EQ(
        store.addCertificate(makeCertificate(2U, CertificateType::Leaf, 10U, 20U)), Result::Ok);

    Certificate const* leaf = store.findByType(CertificateType::Leaf);
    ASSERT_NE(leaf, nullptr);
    EXPECT_EQ(leaf->info.id, 2U);

    EXPECT_EQ(store.findByType(CertificateType::Device), nullptr);
}

TEST(CertificateStoreTest, FindBySubjectId)
{
    CertificateStore store;
    ASSERT_EQ(
        store.addCertificate(makeCertificate(1U, CertificateType::Root, 0U, 10U)), Result::Ok);

    Certificate const* found = store.findBySubjectId(10U);
    ASSERT_NE(found, nullptr);
    EXPECT_EQ(found->info.id, 1U);
    EXPECT_EQ(store.findBySubjectId(11U), nullptr);
}

TEST(CertificateStoreTest, CountAndClear)
{
    CertificateStore store;
    ASSERT_EQ(
        store.addCertificate(makeCertificate(1U, CertificateType::Root, 0U, 10U)), Result::Ok);
    ASSERT_EQ(
        store.addCertificate(makeCertificate(2U, CertificateType::Leaf, 10U, 20U)), Result::Ok);
    EXPECT_EQ(store.count(), 2U);

    store.clear();
    EXPECT_EQ(store.count(), 0U);
    EXPECT_TRUE(store.empty());
}

TEST(CertificateStoreTest, RawAddCopiesData)
{
    CertificateStore store;
    uint8_t data[4]      = {0x01U, 0x02U, 0x03U, 0x04U};
    uint8_t signature[2] = {0x05U, 0x06U};
    CertificateInfo info;
    info.id        = 7U;
    info.subjectId = 70U;

    ASSERT_EQ(
        store.addCertificate(info, data, sizeof(data), signature, sizeof(signature)), Result::Ok);

    data[0]      = 0xFFU;
    signature[0] = 0xFFU;

    Certificate const* stored = store.getCertificate(7U);
    ASSERT_NE(stored, nullptr);
    ASSERT_EQ(stored->der.size(), sizeof(data));
    EXPECT_EQ(stored->der[0], 0x01U);
    ASSERT_EQ(stored->signature.size(), sizeof(signature));
    EXPECT_EQ(stored->signature[0], 0x05U);
}

TEST(CertificateStoreTest, RawAddRejectsNullData)
{
    CertificateStore store;
    CertificateInfo info;
    info.id        = 1U;
    info.subjectId = 10U;
    EXPECT_EQ(store.addCertificate(info, nullptr, 4U), Result::InvalidArgument);
}

TEST(CertificateStoreTest, RawAddRejectsEmptyData)
{
    CertificateStore store;
    CertificateInfo info;
    info.id         = 1U;
    info.subjectId  = 10U;
    uint8_t data[1] = {0x00U};
    EXPECT_EQ(store.addCertificate(info, data, 0U), Result::InvalidArgument);
}

TEST(CertificateStoreTest, RawAddRejectsOversizedData)
{
    CertificateStore store;
    CertificateInfo info;
    info.id                                 = 1U;
    info.subjectId                          = 10U;
    uint8_t data[MAX_CERTIFICATE_SIZE + 1U] = {};
    EXPECT_EQ(store.addCertificate(info, data, sizeof(data)), Result::InvalidArgument);
    EXPECT_TRUE(store.empty());
}

TEST(CertificateStoreTest, RawAddRejectsSignatureTooLarge)
{
    CertificateStore store;
    CertificateInfo info;
    info.id                                    = 1U;
    info.subjectId                             = 10U;
    uint8_t data[4]                            = {0x01U, 0x02U, 0x03U, 0x04U};
    uint8_t signature[MAX_SIGNATURE_SIZE + 1U] = {};
    EXPECT_EQ(
        store.addCertificate(info, data, sizeof(data), signature, sizeof(signature)),
        Result::InvalidArgument);
    EXPECT_TRUE(store.empty());
}

TEST(CertificateStoreTest, RawAddRejectsSignatureWithoutPointer)
{
    CertificateStore store;
    CertificateInfo info;
    info.id         = 1U;
    info.subjectId  = 10U;
    uint8_t data[4] = {0x01U, 0x02U, 0x03U, 0x04U};
    EXPECT_EQ(store.addCertificate(info, data, sizeof(data), nullptr, 2U), Result::InvalidArgument);
}

} // namespace
