/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <certmanager/CsmSignatureVerifier.h>

#include <gtest/gtest.h>

namespace
{

using namespace certmanager;

csm::SoftwareCryptoService& crypto() { return csm::SoftwareCryptoService::instance(); }

csm::KeyHandle importKey()
{
    uint8_t key[32];
    for (size_t i = 0U; i < sizeof(key); ++i)
    {
        key[i] = static_cast<uint8_t>(i);
    }
    return crypto().importKey(csm::KeyType::HmacSha256, key, sizeof(key));
}

Certificate makeIssuer(csm::KeyHandle const& key)
{
    Certificate issuer;
    issuer.info.publicKeyId = static_cast<uint16_t>(key.id);
    return issuer;
}

Certificate makeSubject(csm::KeyHandle const& key)
{
    Certificate subject;
    for (uint8_t i = 0U; i < 8U; ++i)
    {
        subject.der.push_back(static_cast<uint8_t>(0xA0U + i));
    }
    uint8_t mac[32] = {};
    EXPECT_TRUE(crypto().hmacSha256(key, subject.der.data(), subject.der.size(), mac));
    for (auto byte : mac)
    {
        subject.signature.push_back(byte);
    }
    return subject;
}

TEST(CsmSignatureVerifierTest, VerifyValidHmac)
{
    csm::KeyHandle const key = importKey();
    CsmSignatureVerifier verifier{crypto()};
    EXPECT_TRUE(verifier.verify(makeSubject(key), makeIssuer(key)));
}

TEST(CsmSignatureVerifierTest, VerifyRejectsTamperedData)
{
    csm::KeyHandle const key = importKey();
    CsmSignatureVerifier verifier{crypto()};
    Certificate subject = makeSubject(key);
    subject.der[0] ^= 0xFFU;
    EXPECT_FALSE(verifier.verify(subject, makeIssuer(key)));
}

TEST(CsmSignatureVerifierTest, VerifyRejectsTamperedSignature)
{
    csm::KeyHandle const key = importKey();
    CsmSignatureVerifier verifier{crypto()};
    Certificate subject = makeSubject(key);
    subject.signature[0] ^= 0xFFU;
    EXPECT_FALSE(verifier.verify(subject, makeIssuer(key)));
}

TEST(CsmSignatureVerifierTest, VerifyRejectsUnknownKeyId)
{
    csm::KeyHandle const key = importKey();
    CsmSignatureVerifier verifier{crypto()};
    Certificate issuer      = makeIssuer(key);
    issuer.info.publicKeyId = 0U;
    EXPECT_FALSE(verifier.verify(makeSubject(key), issuer));
}

TEST(CsmSignatureVerifierTest, VerifyRejectsEmptyInputs)
{
    csm::KeyHandle const key = importKey();
    CsmSignatureVerifier verifier{crypto()};
    Certificate subject = makeSubject(key);
    subject.signature.clear();
    EXPECT_FALSE(verifier.verify(subject, makeIssuer(key)));

    subject = makeSubject(key);
    subject.der.clear();
    EXPECT_FALSE(verifier.verify(subject, makeIssuer(key)));
}

} // namespace
