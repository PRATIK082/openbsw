/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <securedpdu/SecuredFrameHandler.h>

namespace securedpdu
{

SecuredFrameHandler::SecuredFrameHandler(SecuredPduHandler& handler) : _handler(handler) {}

bool SecuredFrameHandler::onTransmit(uint32_t pduId,
                                     uint8_t const* payload,
                                     uint16_t payloadLength,
                                     uint8_t* out,
                                     uint16_t outCapacity,
                                     uint16_t& outLength)
{
    return _handler.buildSecuredPdu(pduId, payload, payloadLength, out, outCapacity, outLength);
}

bool SecuredFrameHandler::onReceive(uint32_t pduId,
                                    uint8_t const* data,
                                    uint16_t length,
                                    uint8_t* payloadOut,
                                    uint16_t payloadCapacity,
                                    uint16_t& payloadLength)
{
    return _handler.verifySecuredPdu(
        pduId, data, length, payloadOut, payloadCapacity, payloadLength);
}

} // namespace securedpdu
