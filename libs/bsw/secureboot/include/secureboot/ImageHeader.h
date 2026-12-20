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
 * \ingroup secureboot
 */

#pragma once

#include <cstddef>
#include <cstdint>

#include <etl/array.h>
#include <etl/span.h>

namespace secureboot
{

/// Result of parsing a serialized boot image header.
enum class HeaderResult : std::uint8_t
{
    Ok,
    InvalidHeader,
    ImageTooLarge
};

/// Header of a signed boot image.
///
/// Serialized layout (little-endian):
///
/// | Offset | Size | Field                 |
/// | ------ | ---- | --------------------- |
/// | 0      | 4    | magic                 |
/// | 4      | 2    | format version        |
/// | 6      | 2    | reserved (zero)       |
/// | 8      | 4    | image length          |
/// | 12     | 4    | anti-rollback counter |
/// | 16     | 32   | SHA-256 image hash    |
/// | 48     | 2    | signature length      |
/// | 50     | 2    | reserved (zero)       |
/// | 52     | n    | signature             |
/// | 52 + n | m    | payload               |
///
/// The signature is a view into the parsed buffer, which must outlive the
/// header.
struct ImageHeader
{
    static constexpr std::uint32_t MAGIC              = 0x4F425357U; // "OBSW"
    static constexpr std::uint16_t FORMAT_VERSION     = 1U;
    static constexpr std::size_t HASH_LENGTH          = 32U;
    static constexpr std::size_t MAX_SIGNATURE_LENGTH = 512U;
    static constexpr std::size_t SERIALIZED_SIZE      = 52U;

    std::uint32_t magic{0U};
    std::uint16_t version{0U};
    std::uint32_t imageLength{0U};
    std::uint32_t antiRollbackCounter{0U};
    etl::array<std::uint8_t, HASH_LENGTH> imageHash{};
    etl::span<std::uint8_t const> signature{};

    /// Strictly parse \p buffer.
    ///
    /// \param buffer         Complete serialized image.
    /// \param maxImageLength Upper bound for the payload length.
    /// \param header         Parsed header on success.
    /// \param payload        View of the payload on success.
    /// \return Ok on success, InvalidHeader for a malformed header and
    ///         ImageTooLarge when the declared image exceeds \p maxImageLength
    ///         or does not fit into \p buffer.
    static HeaderResult parse(
        etl::span<std::uint8_t const> buffer,
        std::size_t maxImageLength,
        ImageHeader& header,
        etl::span<std::uint8_t const>& payload);
};

} // namespace secureboot
