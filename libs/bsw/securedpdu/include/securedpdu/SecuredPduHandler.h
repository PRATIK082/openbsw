/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

/**
 * \file
 * \ingroup securedpdu
 * \trace TEST: SecuredPduTest (libs/bsw/securedpdu/test)
 */

#pragma once

#include <csm/Csm.h>
#include <keym/KeyM.h>
#include <securedpdu/FreshnessManager.h>

#include <cstddef>
#include <cstdint>

namespace securedpdu
{

/// Size of the freshness counter on the wire (big endian).
static constexpr size_t FRESHNESS_LENGTH = 4U;

/// Longest authenticator (truncated HMAC-SHA256) supported on the wire.
static constexpr size_t MAX_AUTHENTICATOR_LENGTH = 32U;

/// Default authenticator length: 8 bytes (64 bit truncated HMAC-SHA256).
static constexpr size_t DEFAULT_AUTHENTICATOR_LENGTH = 8U;

/// Configuration of one secured PDU.
struct SecuredPduConfig
{
    uint32_t pduId{0U};
    /// Id of the HMAC key in keym.
    uint16_t keyId{0U};
    /// Number of MAC bytes appended to the PDU (1..32).
    uint8_t authenticatorLength{static_cast<uint8_t>(DEFAULT_AUTHENTICATOR_LENGTH)};
    /// Number of counters behind the last accepted one that are still accepted.
    uint8_t replayWindow{0U};
};

/**
 * Authenticates PDUs with a truncated HMAC-SHA256 and a freshness counter.
 *
 * Wire format (all fields big endian):
 *
 *     payload | freshness counter (4 bytes) | truncated MAC (N bytes)
 *
 * The MAC covers payload and freshness counter. Keys are looked up per PDU in
 * keym and used through csm::ICryptoService; both are injected so the handler
 * can be tested without hardware crypto or NVM.
 *
 * \req SYS-SEC-001 Authenticate PDUs with truncated HMAC-SHA256.
 * \req SYS-SEC-002 Reject replayed PDUs using a freshness counter.
 */
class SecuredPduHandler
{
public:
    SecuredPduHandler(keym::KeyM& keyM, csm::ICryptoService& crypto, FreshnessManager& freshness);

    SecuredPduHandler(SecuredPduHandler const&)            = delete;
    SecuredPduHandler& operator=(SecuredPduHandler const&) = delete;

    /// Install the PDU table and configure the injected FreshnessManager.
    /// \return false on invalid or duplicate configuration.
    bool init(SecuredPduConfig const* configs, size_t count);

    bool isInitialized() const { return _initialized; }

    /// Build a secured PDU into \p out. \p payload may alias \p out.
    /// \param[out] outLength Total length written to \p out.
    bool buildSecuredPdu(uint32_t pduId,
                         uint8_t const* payload,
                         uint16_t payloadLength,
                         uint8_t* out,
                         uint16_t outCapacity,
                         uint16_t& outLength);

    /// Verify MAC and freshness of \p data and copy the payload to
    /// \p payloadOut.
    /// \param[out] payloadLength Payload length of the verified PDU.
    bool verifySecuredPdu(uint32_t pduId,
                          uint8_t const* data,
                          uint16_t length,
                          uint8_t* payloadOut,
                          uint16_t payloadCapacity,
                          uint16_t& payloadLength);

    SecuredPduConfig const* getConfig(uint32_t pduId) const;

private:
    SecuredPduConfig const* find(uint32_t pduId) const;

    keym::KeyM& _keyM;
    csm::ICryptoService& _crypto;
    FreshnessManager& _freshness;
    SecuredPduConfig _configs[MAX_SECURED_PDUS]{};
    size_t _configCount{0U};
    bool _initialized{false};
};

} // namespace securedpdu
