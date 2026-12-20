/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <flashtransfer/BankedFlashManager.h>

#include <persistence/Crc.h>

namespace flashtransfer
{

namespace
{

constexpr uint32_t CRC_INITIAL_VALUE = 0xFFFFFFFFUL;
constexpr uint32_t CRC_FINAL_XOR     = 0xFFFFFFFFUL;
constexpr uint32_t CRC_CHUNK_SIZE    = 64U;

} // namespace

BankedFlashManager::BankedFlashManager(
    ::flash::IFlashDriver& driver, IBankMetadataStorage& storage, BankLayout const& layout)
: _driver(driver), _storage(storage), _layout(layout), _inactiveBankSink(*this)
{}

bool BankedFlashManager::init() { return resume(); }

bool BankedFlashManager::resume()
{
    BankMetadata loaded;
    if (_storage.load(loaded))
    {
        _metadata = loaded;
    }
    else
    {
        _metadata = BankMetadata::createDefault();
    }
    _initialized      = true;
    _updateInProgress = false;
    _writtenImageSize = 0U;

    if (_metadata.state == BankMetadata::State::Pending)
    {
        bool valid = false;
        if (isBank(_metadata.pendingBank))
        {
            valid = verifyBankImage(_metadata.pendingBank);
        }
        if (!valid)
        {
            // Power loss during/before validation: the candidate is unusable,
            // keep booting the old bank.
            BankMetadata next = _metadata;
            next.pendingBank  = Bank::None;
            next.state        = BankMetadata::State::Idle;
            next.imageSize    = 0U;
            next.imageCrc     = 0U;
            next.imageVersion = 0U;
            _metadata         = next;
            (void)_storage.save(next);
        }
    }
    return true;
}

bool BankedFlashManager::beginUpdate(BankRange& range)
{
    range = BankRange{};
    if (!_initialized || _updateInProgress || (_metadata.state == BankMetadata::State::Pending))
    {
        return false;
    }

    // A validated update keeps the previous bank as fallback. Starting a new
    // update erases that bank, so drop the fallback first: otherwise a
    // rollback after a power loss would restore an erased image.
    if ((_metadata.state == BankMetadata::State::Validated)
        || (_metadata.state == BankMetadata::State::Rollback))
    {
        BankMetadata next = _metadata;
        next.previousBank = Bank::None;
        next.state        = BankMetadata::State::Idle;
        if (!saveMetadata(next))
        {
            return false;
        }
    }

    Bank const inactive = otherBank(_metadata.activeBank);
    if (!_layout.isValid() || !isBank(inactive))
    {
        return false;
    }
    if (_driver.erase(_layout.address(inactive), _layout.size(inactive))
        != ::flash::IFlashDriver::FLASH_OP_SUCCESSFUL)
    {
        return false;
    }

    _writtenImageSize = 0U;
    _updateInProgress = true;
    range.address     = _layout.address(inactive);
    range.size        = _layout.size(inactive);
    return true;
}

bool BankedFlashManager::writeImage(uint32_t address, uint8_t const* data, uint32_t size)
{
    if (!_updateInProgress || (data == nullptr) || (size == 0U))
    {
        return false;
    }
    Bank const inactive = otherBank(_metadata.activeBank);
    if (!_layout.contains(inactive, address, size))
    {
        return false;
    }
    if (_driver.write(address, data, size) != ::flash::IFlashDriver::FLASH_OP_SUCCESSFUL)
    {
        return false;
    }

    uint32_t const endOffset = (address - _layout.address(inactive)) + size;
    if (endOffset > _writtenImageSize)
    {
        _writtenImageSize = endOffset;
    }
    return true;
}

bool BankedFlashManager::commitUpdate(uint32_t imageCrc, uint32_t imageVersion)
{
    if (!_updateInProgress || (_writtenImageSize == 0U))
    {
        return false;
    }
    if (_driver.flush() != ::flash::IFlashDriver::FLASH_OP_SUCCESSFUL)
    {
        return false;
    }

    BankMetadata next = _metadata;
    next.pendingBank  = otherBank(_metadata.activeBank);
    next.previousBank = Bank::None;
    next.state        = BankMetadata::State::Pending;
    next.imageCrc     = imageCrc;
    next.imageSize    = _writtenImageSize;
    next.imageVersion = imageVersion;
    if (!saveMetadata(next))
    {
        return false;
    }
    _updateInProgress = false;
    return true;
}

bool BankedFlashManager::validateUpdate()
{
    if (!_initialized || (_metadata.state != BankMetadata::State::Pending))
    {
        return false;
    }
    if (!verifyBankImage(_metadata.pendingBank))
    {
        return false;
    }

    BankMetadata next = _metadata;
    next.previousBank = next.activeBank;
    next.activeBank   = next.pendingBank;
    next.pendingBank  = Bank::None;
    next.state        = BankMetadata::State::Validated;
    return saveMetadata(next);
}

bool BankedFlashManager::rollback()
{
    if (_metadata.state == BankMetadata::State::Validated)
    {
        if (!isBank(_metadata.previousBank))
        {
            return false;
        }
        BankMetadata next = _metadata;
        next.activeBank   = next.previousBank;
        next.previousBank = Bank::None;
        next.pendingBank  = Bank::None;
        next.state        = BankMetadata::State::Rollback;
        return saveMetadata(next);
    }
    if (_metadata.state == BankMetadata::State::Pending)
    {
        BankMetadata next = _metadata;
        next.pendingBank  = Bank::None;
        next.state        = BankMetadata::State::Idle;
        next.imageSize    = 0U;
        next.imageCrc     = 0U;
        next.imageVersion = 0U;
        return saveMetadata(next);
    }
    return false;
}

void BankedFlashManager::abortUpdate()
{
    _updateInProgress = false;
    _writtenImageSize = 0U;
}

IFlashSink* BankedFlashManager::getInactiveBankSink() { return &_inactiveBankSink; }

BankedFlashManager::BankRange BankedFlashManager::getInactiveBankRange() const
{
    BankRange range;
    Bank const inactive = otherBank(_metadata.activeBank);
    if (isBank(inactive))
    {
        range.address = _layout.address(inactive);
        range.size    = _layout.size(inactive);
    }
    return range;
}

bool BankedFlashManager::eraseInactiveBankRange(uint32_t address, uint32_t size)
{
    if (!_updateInProgress)
    {
        return false;
    }
    Bank const inactive = otherBank(_metadata.activeBank);
    if (!_layout.contains(inactive, address, size))
    {
        return false;
    }
    return _driver.erase(address, size) == ::flash::IFlashDriver::FLASH_OP_SUCCESSFUL;
}

bool BankedFlashManager::verifyBankImage(Bank bank)
{
    if (!isBank(bank) || (_metadata.imageSize == 0U) || (_metadata.imageSize > _layout.size(bank)))
    {
        return false;
    }

    uint32_t const bankBase        = _layout.address(bank);
    uint8_t buffer[CRC_CHUNK_SIZE] = {0U};
    uint32_t rawCrc                = CRC_INITIAL_VALUE;
    uint32_t offset                = 0U;
    while (offset < _metadata.imageSize)
    {
        uint32_t const remaining = _metadata.imageSize - offset;
        uint32_t const chunk     = (remaining < CRC_CHUNK_SIZE) ? remaining : CRC_CHUNK_SIZE;
        if (_driver.read(bankBase + offset, buffer, chunk)
            != ::flash::IFlashDriver::FLASH_OP_SUCCESSFUL)
        {
            return false;
        }
        // crc32Ieee applies the final XOR on every call; undo it to keep the
        // raw CRC state for the next chunk.
        rawCrc = persistence::crc32Ieee(buffer, chunk, rawCrc) ^ CRC_FINAL_XOR;
        offset += chunk;
    }
    return (rawCrc ^ CRC_FINAL_XOR) == _metadata.imageCrc;
}

bool BankedFlashManager::saveMetadata(BankMetadata const& metadata)
{
    if (!_storage.save(metadata))
    {
        return false;
    }
    _metadata = metadata;
    return true;
}

bool BankedFlashManager::InactiveBankSink::erase(uint32_t address, uint32_t size)
{
    return _manager.eraseInactiveBankRange(address, size);
}

bool BankedFlashManager::InactiveBankSink::write(
    uint32_t address, uint8_t const* data, uint32_t size)
{
    return _manager.writeImage(address, data, size);
}

bool BankedFlashManager::InactiveBankSink::flush()
{
    return _manager._driver.flush() == ::flash::IFlashDriver::FLASH_OP_SUCCESSFUL;
}

} // namespace flashtransfer
