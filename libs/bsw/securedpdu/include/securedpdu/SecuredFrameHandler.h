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
 */

#pragma once

#include <securedpdu/SecuredPduHandler.h>

#include <cstdint>

namespace securedpdu
{

/**
 * Small adapter between framegateway PDU callbacks and SecuredPduHandler.
 *
 * framegateway owns routing; this class only secures outgoing PDUs and
 * verifies incoming ones, so no framegateway internals need to change.
 */
class SecuredFrameHandler
{
public:
    explicit SecuredFrameHandler(SecuredPduHandler& handler);

    /// Authenticate an outgoing PDU (see SecuredPduHandler::buildSecuredPdu).
    bool onTransmit(uint32_t pduId,
                    uint8_t const* payload,
                    uint16_t payloadLength,
                    uint8_t* out,
                    uint16_t outCapacity,
                    uint16_t& outLength);

    /// Verify an incoming PDU (see SecuredPduHandler::verifySecuredPdu).
    bool onReceive(uint32_t pduId,
                   uint8_t const* data,
                   uint16_t length,
                   uint8_t* payloadOut,
                   uint16_t payloadCapacity,
                   uint16_t& payloadLength);

private:
    SecuredPduHandler& _handler;
};

} // namespace securedpdu
