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
 * \ingroup dlt
 */

#pragma once

#include <cstddef>
#include <cstdint>

namespace dlt
{

static constexpr size_t HEADER_SIZE         = 16U;
static constexpr size_t EXTENDED_HEADER_SIZE = 10U;
static constexpr size_t MAX_MESSAGE_SIZE    = 512U;
static constexpr size_t MAX_CONTEXTS        = 8U;

/// DLT log levels, ordered from most to least severe (values match the DLT
/// log-level encoding used in the message info byte).
enum class LogLevel : uint8_t
{
    Fatal   = 1U,
    Error   = 2U,
    Warn    = 3U,
    Info    = 4U,
    Debug   = 5U,
    Verbose = 6U
};

enum class MessageType : uint8_t
{
    Log           = 0U,
    ApplicationTrace = 1U,
    ContextTrace  = 2U,
    Control       = 3U
};

/// Output backend for encoded DLT messages (serial, socket, ring buffer...).
class IDltSink
{
public:
    virtual ~IDltSink() = default;
    virtual void write(uint8_t const* data, uint16_t length) = 0;
};

/// Metadata of one registered application/context pair.
struct ContextInfo
{
    char applicationId[5]{"\0\0\0\0"};
    char contextId[5]{"\0\0\0\0"};
    LogLevel logLevel{LogLevel::Info};
    LogLevel traceLevel{LogLevel::Info};
    uint32_t messageCount{0U};
};

/**
 * Diagnostic Log and Trace (DLT) encoder.
 *
 * Encodes log and trace messages in the DLT wire format
 * (16 byte standard header, 10 byte extended header, payload) and forwards
 * them to a registered sink. Log levels are filtered per application/context.
 *
 * \req SYS-OBS-001 DLT log message encoding and level filtering.
 * \req SYS-OBS-002 Per-context log level configuration.
 * \trace TEST: DltTest (libs/bsw/dlt/test)
 */
class Dlt
{
public:
    Dlt() = default;

    Dlt(Dlt const&)            = delete;
    Dlt& operator=(Dlt const&) = delete;

    static Dlt& instance();

    /// Ecu id written into the standard header. Must be up to 4 characters.
    void setEcuId(char const* ecuId);

    void setSink(IDltSink* sink) { _sink = sink; }
    IDltSink* getSink() const { return _sink; }

    /// Register (or update) an application/context pair. Returns false when
    /// the context table is full.
    bool registerContext(char const* applicationId, char const* contextId);

    void setLogLevel(char const* applicationId, char const* contextId, LogLevel level);
    void setTraceLevel(char const* applicationId, char const* contextId, LogLevel level);
    LogLevel getLogLevel(char const* applicationId, char const* contextId) const;

    /// Set the level used for unregistered contexts.
    void setDefaultLogLevel(LogLevel level) { _defaultLogLevel = level; }
    LogLevel getDefaultLogLevel() const { return _defaultLogLevel; }

    bool isLogEnabled(char const* applicationId, char const* contextId, LogLevel level) const;

    /// Encode and emit a text log message. Returns false when filtered,
    /// unconfigured, or too long.
    bool log(char const* applicationId, char const* contextId, LogLevel level, char const* message);

    /// Encode and emit a binary log message.
    bool log(
        char const* applicationId,
        char const* contextId,
        LogLevel level,
        uint8_t const* data,
        uint16_t length);

    /// Encode and emit a context trace message.
    bool trace(
        char const* applicationId,
        char const* contextId,
        uint8_t traceId,
        uint8_t const* data,
        uint16_t length);

    /// Number of messages that could not be emitted because no sink was set.
    uint32_t getDroppedCount() const { return _droppedCount; }

    /// Number of messages emitted through the sink.
    uint32_t getEmittedCount() const { return _emittedCount; }

    /// Encode one message into \p buffer without emitting it.
    /// Returns the encoded length or 0 on error.
    uint16_t encode(
        MessageType type,
        uint8_t subType,
        char const* applicationId,
        char const* contextId,
        uint8_t const* payload,
        uint16_t payloadLength,
        uint32_t timestamp,
        uint8_t* buffer,
        uint16_t bufferCapacity);

    ContextInfo const* findContext(char const* applicationId, char const* contextId) const;

private:
    ContextInfo* findContext(char const* applicationId, char const* contextId);
    bool emit(
        MessageType type,
        uint8_t subType,
        char const* applicationId,
        char const* contextId,
        uint8_t const* payload,
        uint16_t payloadLength);

    IDltSink* _sink{nullptr};
    ContextInfo _contexts[MAX_CONTEXTS]{};
    size_t _contextCount{0U};
    LogLevel _defaultLogLevel{LogLevel::Info};
    char _ecuId[4]{'O', 'B', 'S', 'W'};
    uint32_t _sessionId{1U};
    uint32_t _timestamp{0U};
    uint32_t _droppedCount{0U};
    uint32_t _emittedCount{0U};
};

/// Simple monotonic performance counter that can be emitted through DLT.
class PerformanceCounter
{
public:
    explicit PerformanceCounter(char const* name) : _name(name) {}

    /// Start measurement at \p nowMs.
    void start(uint32_t nowMs);

    /// Stop measurement at \p nowMs and return the elapsed milliseconds.
    uint32_t stop(uint32_t nowMs);

    uint32_t lastElapsedMs() const { return _lastElapsedMs; }
    char const* name() const { return _name; }

private:
    char const* _name;
    uint32_t _startMs{0U};
    uint32_t _lastElapsedMs{0U};
    bool _running{false};
};

} // namespace dlt
