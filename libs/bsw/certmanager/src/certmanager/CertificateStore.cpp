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

#include <etl/algorithm.h>

namespace certmanager
{

Result CertificateStore::addCertificate(Certificate const& certificate)
{
    if (certificate.info.id == 0U)
    {
        return Result::InvalidArgument;
    }
    if (certificate.der.empty() || (certificate.der.size() > MAX_CERTIFICATE_SIZE))
    {
        return Result::InvalidArgument;
    }
    if (certificate.signature.size() > MAX_SIGNATURE_SIZE)
    {
        return Result::InvalidArgument;
    }
    if (getCertificate(certificate.info.id) != nullptr)
    {
        return Result::AlreadyExists;
    }
    if ((certificate.info.subjectId != 0U)
        && (findBySubjectId(certificate.info.subjectId) != nullptr))
    {
        return Result::AlreadyExists;
    }
    if (certificates_.full())
    {
        return Result::Full;
    }
    certificates_.push_back(certificate);
    return Result::Ok;
}

Result CertificateStore::addCertificate(
    CertificateInfo const& info,
    uint8_t const* der,
    size_t derLength,
    uint8_t const* signature,
    size_t signatureLength)
{
    if ((der == nullptr) || (derLength == 0U) || (derLength > MAX_CERTIFICATE_SIZE))
    {
        return Result::InvalidArgument;
    }
    if ((signature == nullptr) && (signatureLength != 0U))
    {
        return Result::InvalidArgument;
    }
    if (signatureLength > MAX_SIGNATURE_SIZE)
    {
        return Result::InvalidArgument;
    }

    Certificate certificate;
    certificate.info = info;
    certificate.der.resize(derLength);
    etl::copy(der, der + derLength, certificate.der.begin());
    if (signatureLength > 0U)
    {
        certificate.signature.resize(signatureLength);
        etl::copy(signature, signature + signatureLength, certificate.signature.begin());
    }
    return addCertificate(certificate);
}

Result CertificateStore::removeCertificate(uint16_t id)
{
    for (auto it = certificates_.begin(); it != certificates_.end(); ++it)
    {
        if (it->info.id == id)
        {
            certificates_.erase(it);
            return Result::Ok;
        }
    }
    return Result::NotFound;
}

Certificate const* CertificateStore::getCertificate(uint16_t id) const
{
    for (auto const& certificate : certificates_)
    {
        if (certificate.info.id == id)
        {
            return &certificate;
        }
    }
    return nullptr;
}

Certificate const* CertificateStore::findByType(CertificateType type) const
{
    for (auto const& certificate : certificates_)
    {
        if (certificate.info.type == type)
        {
            return &certificate;
        }
    }
    return nullptr;
}

Certificate const* CertificateStore::findBySubjectId(uint16_t subjectId) const
{
    for (auto const& certificate : certificates_)
    {
        if (certificate.info.subjectId == subjectId)
        {
            return &certificate;
        }
    }
    return nullptr;
}

} // namespace certmanager
