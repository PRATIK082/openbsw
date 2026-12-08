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
 * Tests for the dual-bank (A/B) flash update manager: bank selection,
 * validation, rollback and power-loss recovery.
 */
#include "InMemoryFlashDriver.h"

#include "flashtransfer/BankLayout.h"
#include "flashtransfer/BankMetadata.h"
#include "flashtransfer/BankedFlashManager.h"
#include "flashtransfer/FlashMetadataStorage.h"
#include "flashtransfer/FlashTransferSession.h"
#include "flashtransfer/RamMetadataStorage.h"

#include <gtest/gtest.h>

#include <persistence/Crc.h>
#include <cstdint>

namespace
{

using namespace ::flashtransfer;
using ::flashtransfer_test::InMemoryFlashDriver;

class BankedFlashManagerTest : public ::testing::Test
{
public:
    static constexpr uint32_t FLASH_SIZE    = 0x3000U;
    static constexpr uint32_t BANK_SIZE     = 0x100U;
    static constexpr uint32_t METADATA_SIZE = 0x40U;

    BankedFlashManagerTest()
    : flash(FLASH_SIZE)
    , layout{0x1000U, BANK_SIZE, 0x2000U, BANK_SIZE, 0x0000U, METADATA_SIZE}
    , manager(flash, metadataStorage, layout)
    {}

protected:
    InMemoryFlashDriver flash;
    RamMetadataStorage metadataStorage;
    BankLayout layout;
    BankedFlashManager manager;
    uint8_t image[16]
        = {0x10U,
           0x11U,
           0x12U,
           0x13U,
           0x14U,
           0x15U,
           0x16U,
           0x17U,
           0x18U,
           0x19U,
           0x1AU,
           0x1BU,
           0x1CU,
           0x1DU,
           0x1EU,
           0x1FU};
};

/// Programs image into the inactive bank and commits it. Returns the image CRC.
uint32_t commitImage(BankedFlashManager& manager, uint8_t const* image, uint32_t size)
{
    BankedFlashManager::BankRange range;
    EXPECT_TRUE(manager.beginUpdate(range));
    EXPECT_TRUE(manager.writeImage(range.address, image, size));
    uint32_t const crc = persistence::crc32Ieee(image, size);
    EXPECT_TRUE(manager.commitUpdate(crc));
    return crc;
}

/**
 * \desc: A successful update from bank A to bank B switches the active bank
 * \desc: only after the image was validated.
 */
TEST_F(BankedFlashManagerTest, update_from_a_to_b_then_validate_switches_active_bank)
{
    ASSERT_TRUE(manager.init());
    ASSERT_EQ(Bank::A, manager.getActiveBank());
    ASSERT_EQ(BankMetadata::State::Idle, manager.getUpdateState());

    BankedFlashManager::BankRange range;
    ASSERT_TRUE(manager.beginUpdate(range));
    EXPECT_EQ(layout.bankBAddress, range.address);
    EXPECT_EQ(layout.bankBSize, range.size);
    EXPECT_TRUE(manager.isUpdateInProgress());

    ASSERT_TRUE(manager.writeImage(range.address, image, sizeof(image)));
    uint32_t const crc = persistence::crc32Ieee(image, sizeof(image));
    ASSERT_TRUE(manager.commitUpdate(crc, 3U));

    EXPECT_FALSE(manager.isUpdateInProgress());
    EXPECT_EQ(Bank::A, manager.getActiveBank());
    EXPECT_EQ(Bank::B, manager.getPendingBank());
    EXPECT_EQ(BankMetadata::State::Pending, manager.getUpdateState());

    ASSERT_TRUE(manager.validateUpdate());
    EXPECT_EQ(Bank::B, manager.getActiveBank());
    EXPECT_EQ(Bank::None, manager.getPendingBank());
    EXPECT_EQ(BankMetadata::State::Validated, manager.getUpdateState());
}

/**
 * \desc: A wrong image CRC blocks validation and the old bank stays active.
 */
TEST_F(BankedFlashManagerTest, invalid_crc_blocks_validation_and_keeps_old_bank)
{
    ASSERT_TRUE(manager.init());

    BankedFlashManager::BankRange range;
    ASSERT_TRUE(manager.beginUpdate(range));
    ASSERT_TRUE(manager.writeImage(range.address, image, sizeof(image)));
    uint32_t const crc = persistence::crc32Ieee(image, sizeof(image));
    ASSERT_TRUE(manager.commitUpdate(crc ^ 0x1U));

    EXPECT_FALSE(manager.validateUpdate());
    EXPECT_EQ(Bank::A, manager.getActiveBank());
    EXPECT_EQ(Bank::B, manager.getPendingBank());
    EXPECT_EQ(BankMetadata::State::Pending, manager.getUpdateState());
}

/**
 * \desc: After validation the previous bank is kept as fallback and rollback
 * \desc: restores it.
 */
TEST_F(BankedFlashManagerTest, rollback_after_validation_restores_old_bank)
{
    ASSERT_TRUE(manager.init());
    commitImage(manager, image, sizeof(image));
    ASSERT_TRUE(manager.validateUpdate());
    ASSERT_EQ(Bank::B, manager.getActiveBank());

    ASSERT_TRUE(manager.rollback());
    EXPECT_EQ(Bank::A, manager.getActiveBank());
    EXPECT_EQ(Bank::None, manager.getPendingBank());
    EXPECT_EQ(BankMetadata::State::Rollback, manager.getUpdateState());
}

/**
 * \desc: Rollback of a pending (not yet validated) image discards the
 * \desc: candidate and keeps the active bank.
 */
TEST_F(BankedFlashManagerTest, rollback_of_pending_update_discards_candidate)
{
    ASSERT_TRUE(manager.init());
    commitImage(manager, image, sizeof(image));
    ASSERT_EQ(BankMetadata::State::Pending, manager.getUpdateState());

    ASSERT_TRUE(manager.rollback());
    EXPECT_EQ(Bank::A, manager.getActiveBank());
    EXPECT_EQ(Bank::None, manager.getPendingBank());
    EXPECT_EQ(BankMetadata::State::Idle, manager.getUpdateState());
    EXPECT_FALSE(manager.validateUpdate());
}

/**
 * \desc: The metadata survives a manager restart, so boot selection uses the
 * \desc: validated bank of the previous instance.
 */
TEST_F(BankedFlashManagerTest, metadata_persists_across_manager_instances)
{
    {
        BankedFlashManager first(flash, metadataStorage, layout);
        ASSERT_TRUE(first.init());
        commitImage(first, image, sizeof(image));
        ASSERT_TRUE(first.validateUpdate());
        ASSERT_EQ(Bank::B, first.getActiveBank());
    }

    BankedFlashManager second(flash, metadataStorage, layout);
    ASSERT_TRUE(second.init());
    EXPECT_EQ(Bank::B, second.getActiveBank());
    EXPECT_EQ(BankMetadata::State::Validated, second.getUpdateState());
}

/**
 * \desc: Power loss after commit but before validation: the pending bank is
 * \desc: erased/invalid, so resume keeps the old bank and discards the update.
 */
TEST_F(BankedFlashManagerTest, pending_metadata_with_erased_bank_keeps_old_bank_on_resume)
{
    BankMetadata pending = BankMetadata::createDefault();
    pending.activeBank   = Bank::A;
    pending.pendingBank  = Bank::B;
    pending.state        = BankMetadata::State::Pending;
    pending.imageSize    = sizeof(image);
    pending.imageCrc     = persistence::crc32Ieee(image, sizeof(image));
    ASSERT_TRUE(metadataStorage.save(pending));

    BankedFlashManager resumed(flash, metadataStorage, layout);
    ASSERT_TRUE(resumed.init());
    EXPECT_EQ(Bank::A, resumed.getActiveBank());
    EXPECT_EQ(Bank::None, resumed.getPendingBank());
    EXPECT_EQ(BankMetadata::State::Idle, resumed.getUpdateState());
}

/**
 * \desc: Power loss after commit with an intact candidate: resume keeps the
 * \desc: pending metadata so validation can still be requested.
 */
TEST_F(BankedFlashManagerTest, pending_metadata_with_valid_bank_is_kept_on_resume)
{
    ASSERT_EQ(
        ::flash::IFlashDriver::FLASH_OP_SUCCESSFUL,
        flash.write(layout.bankBAddress, image, sizeof(image)));

    BankMetadata pending = BankMetadata::createDefault();
    pending.activeBank   = Bank::A;
    pending.pendingBank  = Bank::B;
    pending.state        = BankMetadata::State::Pending;
    pending.imageSize    = sizeof(image);
    pending.imageCrc     = persistence::crc32Ieee(image, sizeof(image));
    ASSERT_TRUE(metadataStorage.save(pending));

    BankedFlashManager resumed(flash, metadataStorage, layout);
    ASSERT_TRUE(resumed.init());
    EXPECT_EQ(Bank::A, resumed.getActiveBank());
    EXPECT_EQ(Bank::B, resumed.getPendingBank());
    EXPECT_EQ(BankMetadata::State::Pending, resumed.getUpdateState());
    EXPECT_TRUE(resumed.validateUpdate());
    EXPECT_EQ(Bank::B, resumed.getActiveBank());
}

/**
 * \desc: A new update cannot be started while a committed image is pending.
 */
TEST_F(BankedFlashManagerTest, begin_update_is_rejected_while_update_pending)
{
    ASSERT_TRUE(manager.init());
    commitImage(manager, image, sizeof(image));

    BankedFlashManager::BankRange range;
    EXPECT_FALSE(manager.beginUpdate(range));
    EXPECT_EQ(0U, range.address);
    EXPECT_EQ(0U, range.size);
}

/**
 * \desc: beginUpdate erases the inactive bank before it is handed out.
 */
TEST_F(BankedFlashManagerTest, begin_update_erases_inactive_bank)
{
    uint8_t const garbage[8] = {0xAAU, 0xBBU, 0xCCU, 0xDDU, 0xEEU, 0x11U, 0x22U, 0x33U};
    ASSERT_EQ(
        ::flash::IFlashDriver::FLASH_OP_SUCCESSFUL,
        flash.write(layout.bankBAddress, garbage, sizeof(garbage)));
    ASSERT_TRUE(manager.init());

    BankedFlashManager::BankRange range;
    ASSERT_TRUE(manager.beginUpdate(range));
    EXPECT_TRUE(flash.isErased(range.address, sizeof(garbage)));
}

/**
 * \desc: Writes outside the inactive bank are rejected.
 */
TEST_F(BankedFlashManagerTest, writes_outside_inactive_bank_are_rejected)
{
    ASSERT_TRUE(manager.init());
    BankedFlashManager::BankRange range;
    ASSERT_TRUE(manager.beginUpdate(range));

    EXPECT_FALSE(manager.writeImage(layout.bankAAddress, image, sizeof(image)));
    EXPECT_FALSE(manager.getInactiveBankSink()->write(layout.bankAAddress, image, sizeof(image)));
    EXPECT_TRUE(manager.getInactiveBankSink()->write(range.address, image, sizeof(image)));
}

/**
 * \desc: FlashTransferSession programs the inactive bank through the sink
 * \desc: exposed by the manager.
 */
TEST_F(BankedFlashManagerTest, transfer_session_programs_inactive_bank_through_sink)
{
    ASSERT_TRUE(manager.init());
    BankedFlashManager::BankRange range;
    ASSERT_TRUE(manager.beginUpdate(range));

    FlashTransferSession session;
    session.setSink(manager.getInactiveBankSink());
    ASSERT_EQ(
        FlashTransferSession::Status::Ok,
        session.requestDownload(0U, range.address, sizeof(image)));
    ASSERT_EQ(FlashTransferSession::Status::Ok, session.transferData(1U, image, sizeof(image)));
    ASSERT_EQ(FlashTransferSession::Status::Ok, session.transferExit());

    ASSERT_TRUE(manager.commitUpdate(persistence::crc32Ieee(image, sizeof(image))));
    ASSERT_TRUE(manager.validateUpdate());
    EXPECT_EQ(Bank::B, manager.getActiveBank());
}

/**
 * \desc: FlashMetadataStorage round-trips records and always loads the newest
 * \desc: valid one from the alternating slots.
 */
TEST_F(BankedFlashManagerTest, flash_metadata_storage_round_trip)
{
    FlashMetadataStorage storage(flash, layout.metadataAddress, layout.metadataSize);

    BankMetadata first = BankMetadata::createDefault();
    first.imageCrc     = 0x11111111U;
    first.imageSize    = 4U;
    first.imageVersion = 7U;
    ASSERT_TRUE(storage.save(first));

    BankMetadata second = first;
    second.imageCrc     = 0x22222222U;
    second.imageVersion = 8U;
    ASSERT_TRUE(storage.save(second));

    BankMetadata loaded;
    ASSERT_TRUE(storage.load(loaded));
    EXPECT_EQ(0x22222222U, loaded.imageCrc);
    EXPECT_EQ(8U, loaded.imageVersion);
}

/**
 * \desc: A torn write of the newest metadata slot falls back to the previous
 * \desc: record instead of losing the metadata.
 */
TEST_F(BankedFlashManagerTest, flash_metadata_storage_falls_back_to_previous_slot)
{
    FlashMetadataStorage storage(flash, layout.metadataAddress, layout.metadataSize);

    BankMetadata first = BankMetadata::createDefault();
    first.imageCrc     = 0x11111111U;
    ASSERT_TRUE(storage.save(first));

    BankMetadata second = first;
    second.imageCrc     = 0x22222222U;
    ASSERT_TRUE(storage.save(second));

    // The second save goes to the other slot; corrupt it to simulate a torn
    // write.
    flash.poke(storage.getSlotAddress(1U) + 10U, 0x00U);

    BankMetadata loaded;
    ASSERT_TRUE(storage.load(loaded));
    EXPECT_EQ(0x11111111U, loaded.imageCrc);
}

/**
 * \desc: Metadata without a valid CRC is rejected by the storage.
 */
TEST_F(BankedFlashManagerTest, flash_metadata_storage_rejects_corrupted_record)
{
    FlashMetadataStorage storage(flash, layout.metadataAddress, layout.metadataSize);
    BankMetadata record = BankMetadata::createDefault();
    ASSERT_TRUE(storage.save(record));

    flash.poke(storage.getSlotAddress(0U) + 18U, 0x55U);

    BankMetadata loaded;
    EXPECT_FALSE(storage.load(loaded));
}

} // namespace
