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

#include <cstddef>
#include <cstdint>

namespace flashtransfer
{

/// Selects one of the two firmware banks. None marks "no bank", e.g. when no
/// update is pending.
enum class Bank : uint8_t
{
    A    = 0U,
    B    = 1U,
    None = 0xFFU
};

inline bool isBank(Bank bank) { return (bank == Bank::A) || (bank == Bank::B); }

inline Bank otherBank(Bank bank)
{
    if (bank == Bank::A)
    {
        return Bank::B;
    }
    if (bank == Bank::B)
    {
        return Bank::A;
    }
    return Bank::None;
}

/// Serialized update metadata of a dual-bank flash layout.
///
/// The record is stored in a dedicated metadata region and describes which
/// bank boots, which bank holds a candidate image and whether the candidate
/// was validated. A CRC over the record itself protects against torn or
/// corrupted metadata writes.
class BankMetadata
{
public:
    static constexpr uint32_t MAGIC          = 0x424E4B4DU; // "BNKM"
    static constexpr uint16_t FORMAT_VERSION = 1U;
    static constexpr size_t SERIALIZED_SIZE  = 30U;

    enum class State : uint8_t
    {
        /// No update activity.
        Idle      = 0U,
        /// A candidate image was committed to pendingBank but not validated.
        Pending   = 1U,
        /// The candidate was validated; it is active and the previous bank is
        /// kept as fallback.
        Validated = 2U,
        /// The previous bank was restored by rollback().
        Rollback  = 3U
    };

    /// Metadata for a factory-fresh device: bank A is active and idle.
    static BankMetadata createDefault();

    Bank activeBank{Bank::A};
    Bank pendingBank{Bank::None};
    Bank previousBank{Bank::None};
    State state{State::Idle};

    /// Managed by the metadata storage to select the newest record when
    /// multiple metadata slots are used.
    uint32_t sequence{0U};

    uint32_t imageVersion{0U};
    uint32_t imageSize{0U};
    uint32_t imageCrc{0U};

    /// Checks that the bank/state combination is coherent.
    bool isValid() const;

    /// Writes the fixed-size record including its CRC into buffer.
    bool serialize(uint8_t* buffer, size_t bufferSize) const;

    /// Reads and verifies a record written by serialize().
    bool deserialize(uint8_t const* buffer, size_t bufferSize);
};

} // namespace flashtransfer
