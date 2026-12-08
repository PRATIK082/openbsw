/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include "someip/Message.h"

#include "ByteOrder.h"

#include <cstring>
#include <limits>

namespace someip
{

bool isValidMessageType(MessageType const type)
{
    switch (type)
    {
        case MessageType::Request:
        case MessageType::RequestNoReturn:
        case MessageType::Notification:
        case MessageType::Response:
        case MessageType::Error:           return true;
    }
    return false;
}

bool isValidReturnCode(std::uint8_t const value)
{
    return (value <= static_cast<std::uint8_t>(ReturnCode::E2eNoNewData))
           || ((value >= static_cast<std::uint8_t>(ReturnCode::ServiceErrorFirst))
               && (value <= static_cast<std::uint8_t>(ReturnCode::ServiceErrorLast)));
}

Status encode(
    Header const& header,
    std::uint8_t const* payload,
    std::size_t payloadSize,
    std::uint8_t* buffer,
    std::size_t bufferSize,
    std::size_t& written)
{
    written = 0U;

    if ((buffer == nullptr) || ((payload == nullptr) && (payloadSize != 0U)))
    {
        return Status::InvalidArgument;
    }
    if (!isValidMessageType(header.messageType))
    {
        return Status::InvalidMessageType;
    }
    if (!isValidReturnCode(static_cast<std::uint8_t>(header.returnCode)))
    {
        return Status::InvalidReturnCode;
    }
    if (requiresOkReturnCode(header.messageType) && (header.returnCode != ReturnCode::Ok))
    {
        return Status::InvalidReturnCode;
    }
    if (payloadSize > (std::numeric_limits<std::uint32_t>::max() - 8U))
    {
        return Status::InvalidArgument;
    }
    if (bufferSize < (MESSAGE_HEADER_SIZE + payloadSize))
    {
        return Status::BufferTooSmall;
    }

    detail::writeU32(&buffer[0], header.messageId());
    detail::writeU32(&buffer[4], static_cast<std::uint32_t>(8U + payloadSize));
    detail::writeU32(&buffer[8], header.requestId());
    buffer[12] = header.protocolVersion;
    buffer[13] = header.interfaceVersion;
    buffer[14] = static_cast<std::uint8_t>(header.messageType);
    buffer[15] = static_cast<std::uint8_t>(header.returnCode);
    if (payloadSize != 0U)
    {
        std::memcpy(&buffer[MESSAGE_HEADER_SIZE], payload, payloadSize);
    }

    written = MESSAGE_HEADER_SIZE + payloadSize;
    return Status::Ok;
}

Status decode(std::uint8_t const* buffer, std::size_t bufferSize, Message& message)
{
    if (buffer == nullptr)
    {
        return Status::InvalidArgument;
    }
    if (bufferSize < MESSAGE_HEADER_SIZE)
    {
        return Status::BufferTooSmall;
    }

    std::uint32_t const length = detail::readU32(&buffer[4]);
    if (length < 8U)
    {
        return Status::LengthMismatch;
    }
    // The length field covers everything after itself, so it has to match the
    // actual buffer exactly for a single datagram/TCP frame.
    if (static_cast<std::size_t>(length) != (bufferSize - 4U - 4U))
    {
        return Status::LengthMismatch;
    }

    Header header;
    std::uint32_t const messageId = detail::readU32(&buffer[0]);
    std::uint32_t const requestId = detail::readU32(&buffer[8]);
    header.serviceId              = static_cast<std::uint16_t>(messageId >> 16U);
    header.methodId               = static_cast<std::uint16_t>(messageId & 0xFFFFU);
    header.clientId               = static_cast<std::uint16_t>(requestId >> 16U);
    header.sessionId              = static_cast<std::uint16_t>(requestId & 0xFFFFU);
    header.protocolVersion        = buffer[12];
    header.interfaceVersion       = buffer[13];

    MessageType const messageType = static_cast<MessageType>(buffer[14]);
    if (!isValidMessageType(messageType))
    {
        return Status::InvalidMessageType;
    }
    header.messageType = messageType;

    if (!isValidReturnCode(buffer[15]))
    {
        return Status::InvalidReturnCode;
    }
    header.returnCode = static_cast<ReturnCode>(buffer[15]);
    if (requiresOkReturnCode(header.messageType) && (header.returnCode != ReturnCode::Ok))
    {
        return Status::InvalidReturnCode;
    }

    message.header      = header;
    message.payload     = &buffer[MESSAGE_HEADER_SIZE];
    message.payloadSize = bufferSize - MESSAGE_HEADER_SIZE;
    return Status::Ok;
}

} // namespace someip
