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
 * \ingroup flashtransfer
 */

#pragma once

#include <cstdint>
#include <etl/delegate.h>

namespace flashtransfer
{

/// Target for a flash download. Implementations may talk to real flash, a
/// bootloader or a test double.
class IFlashSink
{
public:
    virtual ~IFlashSink() = default;

    /// Erase the memory range [address, address + size).
    virtual bool erase(uint32_t address, uint32_t size) = 0;

    /// Program data into flash at the given address.
    virtual bool write(uint32_t address, uint8_t const* data, uint32_t size) = 0;

    /// Commit buffered writes. The default implementation is a no-op.
    virtual bool flush() { return true; }
};

/**
 * Protocol-independent flash download session.
 *
 * The session implements the state machine shared by UDS RequestDownload
 * (0x34), TransferData (0x36) and TransferExit (0x37):
 * - a download is started and the target range erased,
 * - consecutive data blocks are written while the block sequence counter is
 *   validated,
 * - the download is closed only after the complete range was transferred.
 *
 * \req SYS-UDS-005 Flash download via UDS 0x34/0x36/0x37.
 * \trace TEST: FlashTransferSessionTest (libs/bsw/flashtransfer/test)
 */
class FlashTransferSession
{
public:
    static constexpr uint32_t DEFAULT_MAX_BLOCK_LENGTH = 1026U;
    /// SID + blockSequenceCounter + at least one data byte.
    static constexpr uint32_t MIN_MAX_BLOCK_LENGTH = 3U;

    enum class Status : uint8_t
    {
        Ok,
        InvalidArgument,
        NotConfigured,
        RequestSequenceError,
        RequestOutOfRange,
        WrongBlockSequenceCounter,
        ProgrammingFailure,
        InvalidLength
    };

    void setSink(IFlashSink* sink) { _sink = sink; }
    IFlashSink* getSink() const { return _sink; }

    /// Maximum number of bytes of a TransferData request including SID and
    /// blockSequenceCounter. Values below MIN_MAX_BLOCK_LENGTH are clamped.
    void setMaxBlockLength(uint32_t length);
    uint32_t getMaxBlockLength() const { return _maxBlockLength; }

    /// Called after each successfully written block with (transferred, total).
    void setProgressCallback(::etl::delegate<void(uint32_t, uint32_t)> callback)
    {
        _progressCallback = callback;
    }

    /// Start a download and erase the target range.
    Status requestDownload(uint8_t dataFormatIdentifier, uint32_t startAddress, uint32_t size);

    /// Write one block. The first expected counter is 1, wrapping after 0xFF.
    Status transferData(uint8_t blockSequenceCounter, uint8_t const* data, uint16_t length);

    /// Close a completely transferred download.
    Status transferExit();

    /// Abort the session and clear all transfer state.
    void reset();

    bool isActive() const { return _state != State::Idle; }
    uint32_t getTransferredSize() const { return _transferred; }
    uint32_t getTotalSize() const { return _totalSize; }

private:
    enum class State : uint8_t
    {
        Idle,
        Downloading
    };

    IFlashSink* _sink{nullptr};
    ::etl::delegate<void(uint32_t, uint32_t)> _progressCallback{};
    State _state{State::Idle};
    uint32_t _maxBlockLength{DEFAULT_MAX_BLOCK_LENGTH};
    uint32_t _startAddress{0U};
    uint32_t _totalSize{0U};
    uint32_t _transferred{0U};
    uint8_t _nextBlockSequenceCounter{1U};
};

} // namespace flashtransfer
