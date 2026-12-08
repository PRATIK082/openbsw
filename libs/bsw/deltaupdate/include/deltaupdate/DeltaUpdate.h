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
 * \ingroup deltaupdate
 */

#pragma once

#include <cstddef>
#include <cstdint>

/**
 * Binary delta update (bsdiff-style) for embedded images.
 *
 * A delta reconstructs a new image from an old image plus a compact patch.
 * Both operations are bounded and allocation-free: the caller provides the
 * input and output buffers, the implementation never allocates on the heap.
 *
 * Delta container layout (all integers little endian):
 * - magic[4] "OBDU"
 * - version: uint16 (see FORMAT_VERSION)
 * - reserved: uint16 (must be ignored by readers)
 * - oldSize: uint32
 * - newSize: uint32
 * - newCrc32: uint32 (CRC-32/ISO-HDLC of the reconstructed image)
 * - blocks until the end of the delta
 *
 * Block layout:
 * - diffLength: uint32
 * - extraLength: uint32
 * - seek: int64
 * - diff section (expands to exactly diffLength bytes)
 * - extra bytes (extraLength literal bytes)
 *
 * A block reconstructs diffLength bytes by adding the expanded diff bytes to
 * the old image at the current old-image offset, then copies extraLength
 * literal bytes, then advances the old-image offset by seek (which may be
 * negative). The diff section is run-length encoded to keep patches small for
 * unchanged regions:
 * - tag 0x00: zero run, followed by an unsigned LEB128 length
 * - tag 0x01: literal run, followed by an unsigned LEB128 length and that many
 *   literal diff bytes
 */
namespace deltaupdate
{

/// Result of a delta operation.
enum class Status : std::uint8_t
{
    Ok,               ///< Operation succeeded.
    InvalidArgument,  ///< A pointer, size or size combination is not usable.
    InvalidHeader,    ///< Delta magic, version or old-image size does not match.
    CorruptDelta,     ///< Delta payload is malformed or truncated.
    CapacityTooSmall, ///< Output buffer cannot hold the result.
    CrcMismatch,      ///< Reconstructed image does not match the stored CRC-32.
};

/// Magic bytes at the start of every delta ("OBDU").
inline constexpr std::uint8_t MAGIC[4] = {0x4FU, 0x42U, 0x44U, 0x55U};

/// Version of the delta container format.
inline constexpr std::uint16_t FORMAT_VERSION = 1U;

/// Size of the delta header in bytes.
inline constexpr std::size_t HEADER_SIZE = 20U;

/**
 * Create a binary delta that reconstructs \p newData from \p oldData.
 *
 * Matching is hash based: an index of the old image is built on the stack and
 * long equal regions are encoded as zero diff runs, moved regions as seeks.
 *
 * \param oldData         old image, may be null only if \p oldSize is 0
 * \param oldSize         size of the old image in bytes
 * \param newData         new image, may be null only if \p newSize is 0
 * \param newSize         size of the new image in bytes
 * \param output          buffer that receives the delta
 * \param outputCapacity  capacity of \p output in bytes
 * \param outputLength    receives the delta size on success, 0 otherwise
 * \return Status::Ok on success, Status::InvalidArgument for unusable
 *         arguments or images larger than 4 GiB, Status::CapacityTooSmall if
 *         the delta does not fit into \p output
 */
Status createDelta(std::uint8_t const* oldData,
                   std::size_t oldSize,
                   std::uint8_t const* newData,
                   std::size_t newSize,
                   std::uint8_t* output,
                   std::size_t outputCapacity,
                   std::size_t& outputLength);

/**
 * Reconstruct the new image from \p oldData and \p delta.
 *
 * The delta is fully validated before it is trusted: header magic, version and
 * old-image size, every block length against the remaining input and output,
 * every old-image access and the final CRC-32 of the reconstructed image. A
 * malformed delta never causes an out-of-bounds read or write.
 *
 * \param oldData         old image, may be null only if \p oldSize is 0
 * \param oldSize         size of the old image in bytes
 * \param delta           delta created by createDelta
 * \param deltaSize       size of \p delta in bytes
 * \param output          buffer that receives the new image
 * \param outputCapacity  capacity of \p output in bytes
 * \param outputLength    receives the new image size on success, 0 otherwise
 * \return Status::Ok on success, Status::InvalidArgument for unusable
 *         arguments, Status::InvalidHeader for a bad or mismatching header,
 *         Status::CapacityTooSmall if the new image does not fit into
 *         \p output, Status::CorruptDelta for a malformed payload and
 *         Status::CrcMismatch if the reconstructed image fails the CRC check
 */
Status applyDelta(std::uint8_t const* oldData,
                  std::size_t oldSize,
                  std::uint8_t const* delta,
                  std::size_t deltaSize,
                  std::uint8_t* output,
                  std::size_t outputCapacity,
                  std::size_t& outputLength);

} // namespace deltaupdate
