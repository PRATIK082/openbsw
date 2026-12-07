/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <flashtransfer/FlashTransferSession.h>

namespace flashtransfer
{

void FlashTransferSession::setMaxBlockLength(uint32_t length)
{
    _maxBlockLength = (length < MIN_MAX_BLOCK_LENGTH) ? MIN_MAX_BLOCK_LENGTH : length;
}

FlashTransferSession::Status FlashTransferSession::requestDownload(
    uint8_t dataFormatIdentifier, uint32_t startAddress, uint32_t size)
{
    if (_sink == nullptr)
    {
        return Status::NotConfigured;
    }
    if (_state != State::Idle)
    {
        return Status::RequestSequenceError;
    }
    // 0x00 means neither compression nor encryption is applied.
    if (dataFormatIdentifier != 0U)
    {
        return Status::InvalidArgument;
    }
    if (size == 0U)
    {
        return Status::RequestOutOfRange;
    }
    if ((static_cast<uint64_t>(startAddress) + static_cast<uint64_t>(size)) > 0xFFFFFFFFULL)
    {
        return Status::RequestOutOfRange;
    }
    if (!_sink->erase(startAddress, size))
    {
        return Status::ProgrammingFailure;
    }

    _startAddress              = startAddress;
    _totalSize                 = size;
    _transferred               = 0U;
    _nextBlockSequenceCounter  = 1U;
    _state                     = State::Downloading;
    return Status::Ok;
}

FlashTransferSession::Status FlashTransferSession::transferData(
    uint8_t blockSequenceCounter, uint8_t const* data, uint16_t length)
{
    if (_sink == nullptr)
    {
        return Status::NotConfigured;
    }
    if (_state != State::Downloading)
    {
        return Status::RequestSequenceError;
    }
    if ((data == nullptr) || (length == 0U))
    {
        return Status::InvalidLength;
    }
    if (blockSequenceCounter != _nextBlockSequenceCounter)
    {
        return Status::WrongBlockSequenceCounter;
    }
    // maxBlockLength includes the SID and the blockSequenceCounter.
    if (static_cast<uint32_t>(length) > (_maxBlockLength - 2U))
    {
        return Status::InvalidLength;
    }
    if (static_cast<uint32_t>(length) > (_totalSize - _transferred))
    {
        return Status::RequestOutOfRange;
    }
    if (!_sink->write(_startAddress + _transferred, data, static_cast<uint32_t>(length)))
    {
        return Status::ProgrammingFailure;
    }

    _transferred += static_cast<uint32_t>(length);
    _nextBlockSequenceCounter
        = (_nextBlockSequenceCounter == 0xFFU)
              ? 0U
              : static_cast<uint8_t>(_nextBlockSequenceCounter + 1U);
    if (_progressCallback.is_valid())
    {
        _progressCallback(_transferred, _totalSize);
    }
    return Status::Ok;
}

FlashTransferSession::Status FlashTransferSession::transferExit()
{
    if (_sink == nullptr)
    {
        return Status::NotConfigured;
    }
    if (_state != State::Downloading)
    {
        return Status::RequestSequenceError;
    }
    if (_transferred != _totalSize)
    {
        return Status::RequestSequenceError;
    }
    if (!_sink->flush())
    {
        return Status::ProgrammingFailure;
    }

    reset();
    return Status::Ok;
}

void FlashTransferSession::reset()
{
    _state                    = State::Idle;
    _startAddress             = 0U;
    _totalSize                = 0U;
    _transferred              = 0U;
    _nextBlockSequenceCounter = 1U;
}

} // namespace flashtransfer
