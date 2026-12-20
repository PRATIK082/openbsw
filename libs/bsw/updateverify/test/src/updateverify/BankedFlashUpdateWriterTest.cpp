/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <updateverify/BankedFlashUpdateWriter.h>
#include <updateverify/HmacSignatureVerifier.h>
#include <updateverify/InMemoryRollbackCounterStorage.h>
#include <updateverify/UpdateVerifier.h>

#include <bsp/flash/IFlashDriver.h>
#include <flashtransfer/BankLayout.h>
#include <flashtransfer/BankedFlashManager.h>
#include <flashtransfer/RamMetadataStorage.h>

#include <array>
#include <cstdint>
#include <vector>

#include <gtest/gtest.h>

#include "TestHelpers.h"

namespace
{

using updateverify::BankedFlashUpdateWriter;
using updateverify::HmacSignatureVerifier;
using updateverify::InMemoryRollbackCounterStorage;
using updateverify::UpdateManifest;
using updateverify::UpdateVerifier;

constexpr std::uint32_t BANK_SIZE     = 0x1000U;
constexpr std::uint32_t METADATA_SIZE = 64U;
constexpr std::uint32_t FLASH_SIZE    = (2U * BANK_SIZE) + METADATA_SIZE;

/// Minimal NOR flash double: erased cells read as 0xFF.
class RamFlashDriver : public flash::IFlashDriver
{
public:
    explicit RamFlashDriver(std::uint32_t size) : _memory(size, ERASED_BYTE) {}

    FlashOperationStatus
    read(std::uint32_t source, std::uint8_t* destination, std::uint32_t size) override
    {
        if ((destination == nullptr)
            || ((static_cast<std::uint64_t>(source) + size) > _memory.size()))
        {
            return FLASH_OP_FAILED;
        }
        for (std::uint32_t i = 0U; i < size; ++i)
        {
            destination[i] = _memory[source + i];
        }
        return FLASH_OP_SUCCESSFUL;
    }

    FlashOperationStatus
    write(std::uint32_t destination, std::uint8_t const* source, std::uint32_t size) override
    {
        if (_failWrites || (source == nullptr)
            || ((static_cast<std::uint64_t>(destination) + size) > _memory.size()))
        {
            return FLASH_OP_FAILED;
        }
        for (std::uint32_t i = 0U; i < size; ++i)
        {
            _memory[destination + i] = source[i];
        }
        return FLASH_OP_SUCCESSFUL;
    }

    FlashOperationStatus erase(std::uint32_t address, std::uint32_t size) override
    {
        if ((static_cast<std::uint64_t>(address) + size) > _memory.size())
        {
            return FLASH_OP_FAILED;
        }
        for (std::uint32_t i = 0U; i < size; ++i)
        {
            _memory[address + i] = ERASED_BYTE;
        }
        return FLASH_OP_SUCCESSFUL;
    }

    FlashOperationStatus flush() override { return FLASH_OP_SUCCESSFUL; }

    FlashOperationStatus
    getBlockSize(std::uint32_t /* blockStartAddress */, std::uint32_t& blockSize) override
    {
        blockSize = static_cast<std::uint32_t>(_memory.size());
        return FLASH_OP_SUCCESSFUL;
    }

    std::uint8_t at(std::uint32_t address) const { return _memory[address]; }

    bool isErased(std::uint32_t address, std::uint32_t size) const
    {
        if ((static_cast<std::uint64_t>(address) + size) > _memory.size())
        {
            return false;
        }
        for (std::uint32_t i = 0U; i < size; ++i)
        {
            if (_memory[address + i] != ERASED_BYTE)
            {
                return false;
            }
        }
        return true;
    }

    void setWriteFails(bool fails) { _failWrites = fails; }

private:
    static constexpr std::uint8_t ERASED_BYTE = 0xFFU;

    std::vector<std::uint8_t> _memory;
    bool _failWrites{false};
};

std::array<std::uint8_t, 128> makeImage()
{
    std::array<std::uint8_t, 128> image{};
    for (std::size_t i = 0U; i < image.size(); ++i)
    {
        image[i] = static_cast<std::uint8_t>((i * 5U) + 7U);
    }
    return image;
}

std::array<std::uint8_t, 128> const IMAGE = makeImage();

class BankedFlashUpdateWriterTest : public ::testing::Test
{
protected:
    BankedFlashUpdateWriterTest()
    : _key(updateverify_test::importTestKey(_crypto))
    , _signatureVerifier(_crypto, _key)
    , _layout{0U, BANK_SIZE, BANK_SIZE, BANK_SIZE, 2U * BANK_SIZE, METADATA_SIZE}
    , _flashManager(_flashDriver, _metadataStorage, _layout)
    , _writer(_verifier, _flashManager)
    {
        _verifier.configure(_crypto, _signatureVerifier, _counterStorage);
    }

    void SetUp() override { ASSERT_TRUE(_flashManager.init()); }

    UpdateManifest
    signedManifest(std::uint32_t counter, std::uint8_t const* image, std::size_t imageLength)
    {
        return updateverify_test::makeSignedManifest(
            _crypto, _key, image, imageLength, counter, 0x1111U);
    }

    csm::ICryptoService& _crypto = csm::SoftwareCryptoService::instance();
    csm::KeyHandle _key;
    HmacSignatureVerifier _signatureVerifier;
    InMemoryRollbackCounterStorage _counterStorage;
    UpdateVerifier _verifier;
    RamFlashDriver _flashDriver{FLASH_SIZE};
    flashtransfer::RamMetadataStorage _metadataStorage;
    flashtransfer::BankLayout _layout;
    flashtransfer::BankedFlashManager _flashManager;
    BankedFlashUpdateWriter _writer;
};

} // namespace

TEST_F(BankedFlashUpdateWriterTest, ProgramsVerifiedImageIntoInactiveBank)
{
    UpdateManifest const manifest = signedManifest(1U, IMAGE.data(), IMAGE.size());

    EXPECT_EQ(
        _writer.apply(manifest, IMAGE.data(), IMAGE.size()), BankedFlashUpdateWriter::Status::Ok);
    EXPECT_EQ(_writer.getLastVerificationResult(), UpdateVerifier::Result::Ok);
    EXPECT_EQ(_flashManager.getActiveBank(), flashtransfer::Bank::B);
    EXPECT_EQ(_counterStorage.getCounter(), 1U);
    for (std::size_t i = 0U; i < IMAGE.size(); ++i)
    {
        EXPECT_EQ(_flashDriver.at(BANK_SIZE + static_cast<std::uint32_t>(i)), IMAGE[i]);
    }
}

TEST_F(BankedFlashUpdateWriterTest, LeavesFlashUntouchedWhenVerificationFails)
{
    UpdateManifest const manifest       = signedManifest(1U, IMAGE.data(), IMAGE.size());
    std::array<std::uint8_t, 128> image = IMAGE;
    image[0] ^= 0x01U;

    EXPECT_EQ(
        _writer.apply(manifest, image.data(), image.size()),
        BankedFlashUpdateWriter::Status::VerificationFailed);
    EXPECT_EQ(_writer.getLastVerificationResult(), UpdateVerifier::Result::HashMismatch);
    EXPECT_EQ(_flashManager.getActiveBank(), flashtransfer::Bank::A);
    EXPECT_TRUE(_flashDriver.isErased(BANK_SIZE, IMAGE.size()));
    EXPECT_EQ(_counterStorage.getCounter(), 0U);
}

TEST_F(BankedFlashUpdateWriterTest, RejectsImageLargerThanInactiveBank)
{
    std::vector<std::uint8_t> const image(BANK_SIZE + 1U, 0x5AU);
    UpdateManifest const manifest = signedManifest(1U, image.data(), image.size());

    EXPECT_EQ(
        _writer.apply(manifest, image.data(), image.size()),
        BankedFlashUpdateWriter::Status::FlashError);
    EXPECT_EQ(_writer.getLastVerificationResult(), UpdateVerifier::Result::Ok);
    EXPECT_EQ(_flashManager.getActiveBank(), flashtransfer::Bank::A);
    EXPECT_TRUE(_flashDriver.isErased(BANK_SIZE, BANK_SIZE));
    // Verification succeeded first, so the counter advanced exactly once
    // even though programming was rejected (fail safe, never replayed).
    EXPECT_EQ(_counterStorage.getCounter(), 1U);
}

TEST_F(BankedFlashUpdateWriterTest, ReportsFlashErrorWhenProgrammingFails)
{
    UpdateManifest const manifest = signedManifest(1U, IMAGE.data(), IMAGE.size());
    _flashDriver.setWriteFails(true);

    EXPECT_EQ(
        _writer.apply(manifest, IMAGE.data(), IMAGE.size()),
        BankedFlashUpdateWriter::Status::FlashError);
    EXPECT_EQ(_flashManager.getActiveBank(), flashtransfer::Bank::A);
    EXPECT_EQ(_flashManager.getUpdateState(), flashtransfer::BankMetadata::State::Idle);
}
