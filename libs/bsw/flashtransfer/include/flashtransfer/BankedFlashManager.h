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

#include <bsp/flash/IFlashDriver.h>
#include <flashtransfer/BankLayout.h>
#include <flashtransfer/BankMetadata.h>
#include <flashtransfer/FlashTransferSession.h>
#include <flashtransfer/IBankMetadataStorage.h>

#include <cstdint>

namespace flashtransfer
{

/// Manages a dual-bank (A/B) firmware update with validation and rollback.
///
/// The currently active bank keeps booting while the inactive bank is erased
/// and programmed. Only after the candidate image was committed and its CRC
/// validated does the manager switch the active bank. The previous image is
/// kept as fallback until the next update starts.
///
/// Power-loss safety: metadata is only written after a complete image was
/// transferred. On resume(), a pending bank whose content does not match the
/// recorded CRC is discarded and the old bank stays active.
///
/// \trace TEST: BankedFlashManagerTest (libs/bsw/flashtransfer/test)
class BankedFlashManager
{
public:
    /// Address range of a bank.
    struct BankRange
    {
        uint32_t address{0U};
        uint32_t size{0U};
    };

    BankedFlashManager(
        ::flash::IFlashDriver& driver, IBankMetadataStorage& storage, BankLayout const& layout);

    BankedFlashManager(BankedFlashManager const&)            = delete;
    BankedFlashManager& operator=(BankedFlashManager const&) = delete;

    /// Loads the metadata and performs the power-loss recovery checks. Same
    /// as resume().
    bool init();

    /// Loads the metadata. A pending bank with an invalid image is discarded
    /// so that the previously active bank keeps booting.
    bool resume();

    /// Starts an update: erases the inactive bank and returns its address
    /// range for writing. Rejected while an update is pending.
    bool beginUpdate(BankRange& range);

    /// Programs data into the inactive bank. The range must lie inside the
    /// inactive bank. Images are expected to start at the bank base address.
    bool writeImage(uint32_t address, uint8_t const* data, uint32_t size);

    /// Marks the written image as pending. imageCrc is the CRC-32 (IEEE) over
    /// the first imageSize bytes of the inactive bank.
    bool commitUpdate(uint32_t imageCrc, uint32_t imageVersion = 0U);

    /// Verifies the pending image CRC and makes it the active bank. The
    /// previous bank is retained as fallback.
    bool validateUpdate();

    /// Restores the previous bank after a validation, or discards a pending
    /// image before validation.
    bool rollback();

    /// Aborts an update that has not been committed yet. The partially
    /// written inactive bank is not referenced by the metadata.
    void abortUpdate();

    /// Sink for FlashTransferSession/FlashDriverSink that is restricted to
    /// the inactive bank. Requires beginUpdate().
    IFlashSink* getInactiveBankSink();

    Bank getActiveBank() const { return _metadata.activeBank; }

    Bank getPendingBank() const { return _metadata.pendingBank; }

    BankMetadata::State getUpdateState() const { return _metadata.state; }

    BankMetadata const& getMetadata() const { return _metadata; }

    bool isInitialized() const { return _initialized; }

    bool isUpdateInProgress() const { return _updateInProgress; }

    BankRange getInactiveBankRange() const;

private:
    class InactiveBankSink : public IFlashSink
    {
    public:
        explicit InactiveBankSink(BankedFlashManager& manager) : _manager(manager) {}

        bool erase(uint32_t address, uint32_t size) override;
        bool write(uint32_t address, uint8_t const* data, uint32_t size) override;
        bool flush() override;

    private:
        BankedFlashManager& _manager;
    };

    bool eraseInactiveBankRange(uint32_t address, uint32_t size);
    bool verifyBankImage(Bank bank);
    bool saveMetadata(BankMetadata const& metadata);

    ::flash::IFlashDriver& _driver;
    IBankMetadataStorage& _storage;
    BankLayout _layout;
    BankMetadata _metadata{};
    bool _initialized{false};
    bool _updateInProgress{false};
    uint32_t _writtenImageSize{0U};
    InactiveBankSink _inactiveBankSink;
};

} // namespace flashtransfer
