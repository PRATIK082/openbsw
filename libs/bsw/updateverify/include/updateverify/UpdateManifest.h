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
 * \ingroup updateverify
 */

#pragma once

#include <cstddef>
#include <cstdint>

namespace updateverify
{

/// Size of a SHA-256 digest in bytes.
static constexpr size_t HASH_SIZE = 32U;

/// Upper bound for a stored signature. Covers HMAC-SHA256 (32 bytes) and
/// Ed25519 (64 bytes) without dynamic memory.
static constexpr size_t MAX_SIGNATURE_SIZE = 64U;

/**
 * Signed firmware update manifest.
 *
 * Wire format (all integers little endian):
 * - magic: uint32 ("OBUV")
 * - formatVersion: uint16
 * - targetId: uint32 (hardware/ECU variant the image is built for)
 * - imageLength: uint32
 * - imageHash: 32 bytes (SHA-256 of the image)
 * - antiRollbackCounter: uint32 (must increase with every update)
 * - signatureLength: uint16
 * - signature: signatureLength bytes
 *
 * The signature covers every byte before the signature itself, including
 * signatureLength. The signed region is therefore fixed-size (FIXED_SIZE) and
 * can be verified without re-parsing the manifest.
 *
 * Design decisions:
 * - Fixed-size struct with a bounded signature buffer: no heap, no
 *   exceptions, no dynamic containers.
 * - parse() never leaves a partially decoded manifest behind; on error the
 *   destination is unchanged.
 * - Endianness is explicit in the codec, so the same manifest verifies on
 *   little- and big-endian targets.
 */
struct UpdateManifest
{
    /// Magic bytes "OBUV" read as a little-endian uint32.
    static constexpr uint32_t MAGIC          = 0x5655424FU;
    /// Version of the manifest format described above.
    static constexpr uint16_t FORMAT_VERSION = 1U;
    /// Size of the manifest header without the signature bytes.
    static constexpr size_t FIXED_SIZE       = 52U;

    /// Outcome of parse().
    enum class ParseStatus : uint8_t
    {
        Ok,                     ///< Manifest decoded, all fields valid.
        Truncated,              ///< Buffer is null or shorter than FIXED_SIZE.
        InvalidMagic,           ///< MAGIC field does not match.
        UnsupportedVersion,     ///< formatVersion is not FORMAT_VERSION.
        InvalidSignatureLength, ///< signatureLength is 0 or above MAX_SIGNATURE_SIZE.
        SizeMismatch,           ///< Buffer size is not FIXED_SIZE + signatureLength.
    };

    uint32_t magic{MAGIC};
    uint16_t formatVersion{FORMAT_VERSION};
    uint32_t targetId{0U};
    uint32_t imageLength{0U};
    uint8_t imageHash[HASH_SIZE]{};
    uint32_t antiRollbackCounter{0U};
    uint16_t signatureLength{0U};
    uint8_t signature[MAX_SIGNATURE_SIZE]{};

    /// Decode a serialized manifest from \p data.
    ///
    /// Every field is bounds-checked against \p length before it is read. On
    /// error the manifest is left unchanged.
    ParseStatus parse(uint8_t const* data, size_t length);

    /// True when magic, format version and signature length are in range.
    bool isSupportedFormat() const;

    /// Number of bytes serialize() writes: FIXED_SIZE + signatureLength.
    size_t serializedSize() const;

    /// Serialize the complete manifest into \p output.
    ///
    /// \return number of bytes written, or 0 if \p output is null, the
    ///         manifest is not supported or \p capacity is too small.
    size_t serialize(uint8_t* output, size_t capacity) const;

    /// Size of the region covered by the signature (always FIXED_SIZE).
    size_t signedRegionSize() const { return FIXED_SIZE; }

    /// Serialize the signed region (header including signatureLength) so it
    /// can be passed to ISignatureVerifier.
    ///
    /// \return number of bytes written, or 0 if \p output is null or
    ///         \p capacity is smaller than FIXED_SIZE.
    size_t serializeSignedRegion(uint8_t* output, size_t capacity) const;
};

} // namespace updateverify
