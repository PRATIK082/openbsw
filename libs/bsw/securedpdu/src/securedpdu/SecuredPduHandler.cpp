/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <securedpdu/SecuredPduHandler.h>

#include <cstring>

namespace securedpdu
{
namespace
{
uint32_t readUint32BigEndian(uint8_t const* data)
{
    return (static_cast<uint32_t>(data[0]) << 24U) | (static_cast<uint32_t>(data[1]) << 16U)
           | (static_cast<uint32_t>(data[2]) << 8U) | static_cast<uint32_t>(data[3]);
}

void writeUint32BigEndian(uint8_t* data, uint32_t value)
{
    data[0] = static_cast<uint8_t>(value >> 24U);
    data[1] = static_cast<uint8_t>(value >> 16U);
    data[2] = static_cast<uint8_t>(value >> 8U);
    data[3] = static_cast<uint8_t>(value);
}
} // namespace

SecuredPduHandler::SecuredPduHandler(
    keym::KeyM& keyM, csm::ICryptoService& crypto, FreshnessManager& freshness)
: _keyM(keyM)
, _crypto(crypto)
, _freshness(freshness)
{}

bool SecuredPduHandler::init(SecuredPduConfig const* configs, size_t count)
{
    _initialized = false;
    _configCount = 0U;
    if ((configs == nullptr) || (count == 0U) || (count > MAX_SECURED_PDUS))
    {
        return false;
    }

    for (size_t i = 0U; i < count; ++i)
    {
        SecuredPduConfig const& config = configs[i];
        if ((config.keyId == 0U) || (config.authenticatorLength == 0U)
            || (config.authenticatorLength > MAX_AUTHENTICATOR_LENGTH))
        {
            return false;
        }
        for (size_t j = 0U; j < i; ++j)
        {
            if (configs[j].pduId == config.pduId)
            {
                return false;
            }
        }
    }

    for (size_t i = 0U; i < count; ++i)
    {
        if (!_freshness.configure(configs[i].pduId, configs[i].replayWindow))
        {
            return false;
        }
        _configs[i] = configs[i];
    }
    _configCount = count;
    _initialized = true;
    return true;
}

SecuredPduConfig const* SecuredPduHandler::find(uint32_t pduId) const
{
    for (size_t i = 0U; i < _configCount; ++i)
    {
        if (_configs[i].pduId == pduId)
        {
            return &_configs[i];
        }
    }
    return nullptr;
}

SecuredPduConfig const* SecuredPduHandler::getConfig(uint32_t pduId) const
{
    return find(pduId);
}

bool SecuredPduHandler::buildSecuredPdu(uint32_t pduId,
                                        uint8_t const* payload,
                                        uint16_t payloadLength,
                                        uint8_t* out,
                                        uint16_t outCapacity,
                                        uint16_t& outLength)
{
    outLength                            = 0U;
    SecuredPduConfig const* const config = find(pduId);
    if ((!_initialized) || (config == nullptr))
    {
        return false;
    }
    if ((out == nullptr) || ((payload == nullptr) && (payloadLength > 0U)))
    {
        return false;
    }

    size_t const macInputLength = static_cast<size_t>(payloadLength) + FRESHNESS_LENGTH;
    size_t const securedLength  = macInputLength + config->authenticatorLength;
    if ((securedLength > static_cast<size_t>(outCapacity)) || (securedLength > 0xFFFFU))
    {
        return false;
    }

    csm::KeyHandle handle;
    if (_keyM.load(config->keyId, handle) != keym::Result::Ok)
    {
        return false;
    }

    uint32_t counter = 0U;
    bool success     = _freshness.nextTransmitCounter(pduId, counter);
    if (success)
    {
        // The payload may alias the output buffer.
        if ((payloadLength > 0U) && (payload != out))
        {
            (void)std::memmove(out, payload, payloadLength);
        }
        writeUint32BigEndian(&out[payloadLength], counter);

        uint8_t mac[MAX_AUTHENTICATOR_LENGTH];
        success = _crypto.hmacSha256(handle, out, macInputLength, mac);
        if (success)
        {
            (void)std::memcpy(&out[macInputLength], mac, config->authenticatorLength);
            outLength = static_cast<uint16_t>(securedLength);
        }
    }

    (void)_keyM.release(handle);
    return success;
}

bool SecuredPduHandler::verifySecuredPdu(uint32_t pduId,
                                         uint8_t const* data,
                                         uint16_t length,
                                         uint8_t* payloadOut,
                                         uint16_t payloadCapacity,
                                         uint16_t& payloadLength)
{
    payloadLength                        = 0U;
    SecuredPduConfig const* const config = find(pduId);
    if ((!_initialized) || (config == nullptr) || (data == nullptr))
    {
        return false;
    }

    size_t const overhead = FRESHNESS_LENGTH + config->authenticatorLength;
    if (static_cast<size_t>(length) < overhead)
    {
        return false;
    }

    size_t const plainLength    = static_cast<size_t>(length) - overhead;
    size_t const macInputLength = plainLength + FRESHNESS_LENGTH;
    if (plainLength > static_cast<size_t>(payloadCapacity))
    {
        return false;
    }
    if ((plainLength > 0U) && (payloadOut == nullptr))
    {
        return false;
    }

    csm::KeyHandle handle;
    if (_keyM.load(config->keyId, handle) != keym::Result::Ok)
    {
        return false;
    }

    uint8_t const* const receivedMac = data + macInputLength;
    uint8_t fullMac[MAX_AUTHENTICATOR_LENGTH];
    bool verified = _crypto.hmacSha256(handle, data, macInputLength, fullMac);
    if (verified)
    {
        // csm::ICryptoService::macVerify compares a full-length MAC in constant
        // time. Graft the received truncated authenticator onto the computed
        // suffix so the truncated prefix is compared in constant time, too.
        uint8_t candidate[MAX_AUTHENTICATOR_LENGTH];
        (void)std::memcpy(candidate, receivedMac, config->authenticatorLength);
        (void)std::memcpy(&candidate[config->authenticatorLength],
                          &fullMac[config->authenticatorLength],
                          MAX_AUTHENTICATOR_LENGTH - config->authenticatorLength);
        verified = _crypto.macVerify(
            handle, data, macInputLength, candidate, MAX_AUTHENTICATOR_LENGTH);
    }
    (void)_keyM.release(handle);
    if (!verified)
    {
        return false;
    }

    // Only touch the freshness state after the MAC has been verified.
    uint32_t const counter = readUint32BigEndian(data + plainLength);
    if (!_freshness.acceptReceivedCounter(pduId, counter))
    {
        return false;
    }

    if (plainLength > 0U)
    {
        (void)std::memmove(payloadOut, data, plainLength);
    }
    payloadLength = static_cast<uint16_t>(plainLength);
    return true;
}

} // namespace securedpdu
