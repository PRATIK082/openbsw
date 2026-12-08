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

namespace certmanager
{

CertificateManager::CertificateManager(CertificateStore& store, ISignatureVerifier& verifier)
: store_(&store), verifier_(&verifier)
{}

Result CertificateManager::checkValidity(uint16_t certId, uint64_t nowMs) const
{
    Certificate const* certificate = store_->getCertificate(certId);
    if (certificate == nullptr)
    {
        return Result::NotFound;
    }
    if (nowMs < certificate->info.notBeforeMs)
    {
        return Result::NotYetValid;
    }
    if (nowMs > certificate->info.notAfterMs)
    {
        return Result::Expired;
    }
    return Result::Ok;
}

Result CertificateManager::buildChain(
    uint16_t leafId, uint16_t* chain, size_t capacity, size_t& chainLength) const
{
    chainLength = 0U;

    if (leafId == 0U)
    {
        return Result::NotFound;
    }
    if ((chain == nullptr) && (capacity > 0U))
    {
        return Result::InvalidArgument;
    }

    uint16_t current = leafId;
    for (size_t depth = 0U; depth < MAX_CERTIFICATES; ++depth)
    {
        Certificate const* certificate = store_->getCertificate(current);
        if (certificate == nullptr)
        {
            return (depth == 0U) ? Result::NotFound : Result::ChainIncomplete;
        }

        for (size_t i = 0U; i < chainLength; ++i)
        {
            if (chain[i] == current)
            {
                return Result::ChainIncomplete;
            }
        }

        if (chainLength >= capacity)
        {
            return Result::BufferTooSmall;
        }
        chain[chainLength] = current;
        ++chainLength;

        if (certificate->info.type == CertificateType::Root)
        {
            return Result::Ok;
        }
        if (certificate->info.issuerId == 0U)
        {
            return Result::ChainIncomplete;
        }

        Certificate const* issuer = store_->findBySubjectId(certificate->info.issuerId);
        if (issuer == nullptr)
        {
            return Result::ChainIncomplete;
        }
        current = issuer->info.id;
    }
    return Result::ChainIncomplete;
}

Result CertificateManager::buildChain(uint16_t leafId, CertificateChain& chain) const
{
    chain.clear();

    uint16_t buffer[MAX_CERTIFICATES] = {};
    size_t length                     = 0U;
    Result const result               = buildChain(leafId, buffer, MAX_CERTIFICATES, length);
    for (size_t i = 0U; i < length; ++i)
    {
        chain.push_back(buffer[i]);
    }
    return result;
}

Result CertificateManager::validateChain(uint16_t leafId, uint64_t nowMs) const
{
    uint16_t chain[MAX_CERTIFICATES] = {};
    size_t length                    = 0U;

    Result const chainResult = buildChain(leafId, chain, MAX_CERTIFICATES, length);
    if (chainResult != Result::Ok)
    {
        return chainResult;
    }

    for (size_t i = 0U; i < length; ++i)
    {
        Result const validity = checkValidity(chain[i], nowMs);
        if (validity != Result::Ok)
        {
            return validity;
        }
        if (isRevoked(chain[i]))
        {
            return Result::Revoked;
        }
    }

    if (!isTrustedRoot(chain[length - 1U]))
    {
        return Result::UntrustedRoot;
    }

    for (size_t i = 0U; (i + 1U) < length; ++i)
    {
        Certificate const* subject = store_->getCertificate(chain[i]);
        Certificate const* issuer  = store_->getCertificate(chain[i + 1U]);
        if ((subject == nullptr) || (issuer == nullptr))
        {
            return Result::NotFound;
        }
        if (!verifier_->verify(*subject, *issuer))
        {
            return Result::SignatureInvalid;
        }
    }
    return Result::Ok;
}

Result CertificateManager::revoke(uint16_t certId, RevocationReason reason)
{
    if (store_->getCertificate(certId) == nullptr)
    {
        return Result::NotFound;
    }
    if (isRevoked(certId))
    {
        return Result::AlreadyExists;
    }
    if (revocations_.full())
    {
        return Result::Full;
    }
    revocations_.push_back(RevocationEntry{certId, reason});
    return Result::Ok;
}

bool CertificateManager::isRevoked(uint16_t certId) const
{
    for (auto const& entry : revocations_)
    {
        if (entry.certId == certId)
        {
            return true;
        }
    }
    return false;
}

Result CertificateManager::addTrustedRoot(uint16_t certId)
{
    if (store_->getCertificate(certId) == nullptr)
    {
        return Result::NotFound;
    }
    if (isTrustedRoot(certId))
    {
        return Result::AlreadyExists;
    }
    if (trustedRoots_.full())
    {
        return Result::Full;
    }
    trustedRoots_.push_back(certId);
    return Result::Ok;
}

Result CertificateManager::removeTrustedRoot(uint16_t certId)
{
    for (auto it = trustedRoots_.begin(); it != trustedRoots_.end(); ++it)
    {
        if (*it == certId)
        {
            trustedRoots_.erase(it);
            return Result::Ok;
        }
    }
    return Result::NotFound;
}

bool CertificateManager::isTrustedRoot(uint16_t certId) const
{
    for (auto const id : trustedRoots_)
    {
        if (id == certId)
        {
            return true;
        }
    }
    return false;
}

} // namespace certmanager
