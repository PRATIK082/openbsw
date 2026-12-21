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
 * \ingroup someip
 * \req SYS-MW-003 SOME/IP message header codec.
 * \trace TEST: MessageTest (libs/bsw/someip/test)
 */
#pragma once

#include "someip/Types.h"

#include <cstddef>
#include <cstdint>

namespace someip
{

/// Size of the fixed SOME/IP header in bytes.
constexpr std::size_t MESSAGE_HEADER_SIZE = 16U;

/// SOME/IP message types.
enum class MessageType : std::uint8_t
{
    Request         = 0x00,
    RequestNoReturn = 0x01,
    Notification    = 0x02,
    Response        = 0x80,
    Error           = 0x81,
};

/// SOME/IP return codes (0x20..0x5E are reserved for service specific errors).
enum class ReturnCode : std::uint8_t
{
    Ok                    = 0x00,
    NotOk                 = 0x01,
    UnknownService        = 0x02,
    UnknownMethod         = 0x03,
    NotReady              = 0x04,
    NotReachable          = 0x05,
    Timeout               = 0x06,
    WrongProtocolVersion  = 0x07,
    WrongInterfaceVersion = 0x08,
    MalformedMessage      = 0x09,
    WrongMessageType      = 0x0A,
    E2eRepeated           = 0x0B,
    E2eWrongSequence      = 0x0C,
    E2e                   = 0x0D,
    E2eNotAvailable       = 0x0E,
    E2eNoNewData          = 0x0F,
    ServiceErrorFirst     = 0x20,
    ServiceErrorLast      = 0x5E,
};

/// \return true for message types that expect a response (request flavours).
constexpr bool expectsResponse(MessageType const type) { return type == MessageType::Request; }

/// \return true for message types whose return code has to be E_OK.
constexpr bool requiresOkReturnCode(MessageType const type)
{
    return (type == MessageType::Request) || (type == MessageType::RequestNoReturn)
           || (type == MessageType::Notification) || (type == MessageType::Response);
}

bool isValidMessageType(MessageType type);

/// \return true for defined or service specific return codes.
bool isValidReturnCode(std::uint8_t value);

/// Decoded SOME/IP header fields (the length field is derived from the payload).
struct Header
{
    std::uint16_t serviceId       = 0U;
    std::uint16_t methodId        = 0U;
    std::uint16_t clientId        = 0U;
    std::uint16_t sessionId       = 0U;
    std::uint8_t protocolVersion  = 0x01U;
    std::uint8_t interfaceVersion = 0x00U;
    MessageType messageType       = MessageType::Request;
    ReturnCode returnCode         = ReturnCode::Ok;

    constexpr std::uint32_t messageId() const
    {
        return (static_cast<std::uint32_t>(serviceId) << 16U)
               | static_cast<std::uint32_t>(methodId);
    }

    constexpr std::uint32_t requestId() const
    {
        return (static_cast<std::uint32_t>(clientId) << 16U)
               | static_cast<std::uint32_t>(sessionId);
    }
};

/// A decoded message: header plus a view on the payload inside the input buffer.
struct Message
{
    Header header{};
    std::uint8_t const* payload = nullptr;
    std::size_t payloadSize     = 0U;
};

/// Encode a SOME/IP message into \p buffer.
/// The length field is derived as 8 + \p payloadSize.
/// \param[out] written Number of bytes written on success, 0 otherwise.
Status encode(
    Header const& header,
    std::uint8_t const* payload,
    std::size_t payloadSize,
    std::uint8_t* buffer,
    std::size_t bufferSize,
    std::size_t& written);

/// Decode a SOME/IP message from \p buffer.
/// The payload view points into \p buffer and is valid as long as \p buffer is.
Status decode(std::uint8_t const* buffer, std::size_t bufferSize, Message& message);

} // namespace someip
