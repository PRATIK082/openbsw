/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <dlt/Dlt.h>

#include <cstring>

namespace dlt
{
namespace
{
constexpr uint8_t DLT_PATTERN[4]  = {'D', 'L', 'T', 0x01U};
constexpr uint8_t VERBOSE_FLAG    = 0x01U;
constexpr uint8_t MAX_ID_LENGTH   = 4U;
constexpr size_t PAYLOAD_OFFSET   = HEADER_SIZE + EXTENDED_HEADER_SIZE;

void copyId(char* destination, char const* source)
{
    size_t i = 0U;
    if (source != nullptr)
    {
        for (; (i < MAX_ID_LENGTH) && (source[i] != '\0'); ++i)
        {
            destination[i] = source[i];
        }
    }
    for (; i < (MAX_ID_LENGTH + 1U); ++i)
    {
        destination[i] = '\0';
    }
}

bool idsEqual(char const* left, char const* right)
{
    if ((left == nullptr) || (right == nullptr))
    {
        return false;
    }
    for (size_t i = 0U; i < MAX_ID_LENGTH; ++i)
    {
        char const l = (left[i] == '\0') ? ' ' : left[i];
        char const r = (right[i] == '\0') ? ' ' : right[i];
        if (l != r)
        {
            return false;
        }
    }
    return true;
}

void writeUint16(uint8_t* data, uint16_t value)
{
    data[0] = static_cast<uint8_t>(value >> 8U);
    data[1] = static_cast<uint8_t>(value & 0xFFU);
}

void writeUint32(uint8_t* data, uint32_t value)
{
    data[0] = static_cast<uint8_t>(value >> 24U);
    data[1] = static_cast<uint8_t>(value >> 16U);
    data[2] = static_cast<uint8_t>(value >> 8U);
    data[3] = static_cast<uint8_t>(value & 0xFFU);
}
} // namespace

Dlt& Dlt::instance()
{
    static Dlt instance;
    return instance;
}

void Dlt::setEcuId(char const* ecuId)
{
    copyId(_ecuId, ecuId);
}

bool Dlt::registerContext(char const* applicationId, char const* contextId)
{
    if ((applicationId == nullptr) || (contextId == nullptr))
    {
        return false;
    }

    ContextInfo* existing = findContext(applicationId, contextId);
    if (existing != nullptr)
    {
        return true;
    }
    if (_contextCount >= MAX_CONTEXTS)
    {
        return false;
    }

    ContextInfo& info = _contexts[_contextCount];
    info              = ContextInfo{};
    copyId(info.applicationId, applicationId);
    copyId(info.contextId, contextId);
    ++_contextCount;
    return true;
}

ContextInfo* Dlt::findContext(char const* applicationId, char const* contextId)
{
    for (size_t i = 0U; i < _contextCount; ++i)
    {
        if (idsEqual(_contexts[i].applicationId, applicationId)
            && idsEqual(_contexts[i].contextId, contextId))
        {
            return &_contexts[i];
        }
    }
    return nullptr;
}

ContextInfo const* Dlt::findContext(char const* applicationId, char const* contextId) const
{
    for (size_t i = 0U; i < _contextCount; ++i)
    {
        if (idsEqual(_contexts[i].applicationId, applicationId)
            && idsEqual(_contexts[i].contextId, contextId))
        {
            return &_contexts[i];
        }
    }
    return nullptr;
}

void Dlt::setLogLevel(char const* applicationId, char const* contextId, LogLevel level)
{
    ContextInfo* const info = findContext(applicationId, contextId);
    if (info != nullptr)
    {
        info->logLevel = level;
    }
}

void Dlt::setTraceLevel(char const* applicationId, char const* contextId, LogLevel level)
{
    ContextInfo* const info = findContext(applicationId, contextId);
    if (info != nullptr)
    {
        info->traceLevel = level;
    }
}

LogLevel Dlt::getLogLevel(char const* applicationId, char const* contextId) const
{
    ContextInfo const* const info = findContext(applicationId, contextId);
    return (info != nullptr) ? info->logLevel : _defaultLogLevel;
}

bool Dlt::isLogEnabled(char const* applicationId, char const* contextId, LogLevel level) const
{
    return (static_cast<uint8_t>(level) <= static_cast<uint8_t>(getLogLevel(applicationId, contextId)));
}

uint16_t Dlt::encode(
    MessageType type,
    uint8_t subType,
    char const* applicationId,
    char const* contextId,
    uint8_t const* payload,
    uint16_t payloadLength,
    uint32_t timestamp,
    uint8_t* buffer,
    uint16_t bufferCapacity)
{
    // Verbose argument: 4 byte type info, 2 byte length, then the raw data.
    size_t const total = PAYLOAD_OFFSET + 6U + payloadLength;
    if ((buffer == nullptr) || (bufferCapacity < total))
    {
        return 0U;
    }

    // Standard header.
    buffer[0] = DLT_PATTERN[0];
    buffer[1] = DLT_PATTERN[1];
    buffer[2] = DLT_PATTERN[2];
    buffer[3] = DLT_PATTERN[3];
    for (size_t i = 0U; i < 4U; ++i)
    {
        buffer[4U + i] = static_cast<uint8_t>(_ecuId[i]);
    }
    writeUint32(&buffer[8], _sessionId);
    writeUint32(&buffer[12], timestamp);

    // Extended header: message info, argument count, application and context.
    uint8_t const messageInfo = static_cast<uint8_t>(
        VERBOSE_FLAG | (static_cast<uint8_t>(type) << 1U) | (subType << 4U));
    buffer[16] = messageInfo;
    buffer[17] = 1U; // one verbose argument
    char appId[5];
    char ctxId[5];
    copyId(appId, applicationId);
    copyId(ctxId, contextId);
    for (size_t i = 0U; i < 4U; ++i)
    {
        buffer[18U + i] = static_cast<uint8_t>(appId[i]);
        buffer[22U + i] = static_cast<uint8_t>(ctxId[i]);
    }

    // Verbose payload: one raw argument (type info 0x0000 = binary).
    uint8_t* const out = &buffer[PAYLOAD_OFFSET];
    writeUint32(out, 0U); // type info: binary/raw data
    writeUint16(&out[4], payloadLength);
    if (payloadLength > 0U)
    {
        (void)std::memcpy(&out[6], payload, payloadLength);
    }

    return static_cast<uint16_t>(total);
}

bool Dlt::emit(
    MessageType type,
    uint8_t subType,
    char const* applicationId,
    char const* contextId,
    uint8_t const* payload,
    uint16_t payloadLength)
{
    if (_sink == nullptr)
    {
        ++_droppedCount;
        return false;
    }

    uint8_t buffer[MAX_MESSAGE_SIZE];
    uint16_t const length = encode(
        type,
        subType,
        applicationId,
        contextId,
        payload,
        payloadLength,
        _timestamp,
        buffer,
        static_cast<uint16_t>(sizeof(buffer)));
    if (length == 0U)
    {
        return false;
    }

    _sink->write(buffer, length);
    ++_timestamp;
    ++_emittedCount;

    ContextInfo* const info = findContext(applicationId, contextId);
    if (info != nullptr)
    {
        ++info->messageCount;
    }
    return true;
}

bool Dlt::log(char const* applicationId, char const* contextId, LogLevel level, char const* message)
{
    if ((message == nullptr) || !isLogEnabled(applicationId, contextId, level))
    {
        return false;
    }
    return emit(
        MessageType::Log,
        static_cast<uint8_t>(level),
        applicationId,
        contextId,
        reinterpret_cast<uint8_t const*>(message),
        static_cast<uint16_t>(std::strlen(message)));
}

bool Dlt::log(
    char const* applicationId,
    char const* contextId,
    LogLevel level,
    uint8_t const* data,
    uint16_t length)
{
    if (!isLogEnabled(applicationId, contextId, level))
    {
        return false;
    }
    return emit(
        MessageType::Log, static_cast<uint8_t>(level), applicationId, contextId, data, length);
}

bool Dlt::trace(
    char const* applicationId,
    char const* contextId,
    uint8_t traceId,
    uint8_t const* data,
    uint16_t length)
{
    return emit(MessageType::ContextTrace, traceId, applicationId, contextId, data, length);
}

void PerformanceCounter::start(uint32_t nowMs)
{
    _startMs = nowMs;
    _running = true;
}

uint32_t PerformanceCounter::stop(uint32_t nowMs)
{
    if (!_running)
    {
        return _lastElapsedMs;
    }
    _lastElapsedMs = nowMs - _startMs;
    _running       = false;
    return _lastElapsedMs;
}

} // namespace dlt
