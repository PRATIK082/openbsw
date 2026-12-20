/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <deltaupdate/DeltaUpdate.h>

#include <algorithm>
#include <cstdint>
#include <limits>

#include <persistence/Crc.h>

namespace deltaupdate
{

namespace
{

/// Fixed-size stack index for the hash based matcher. The table is not
/// allocated on the heap; direct-mapped collisions only cost matching quality,
/// never correctness, because every candidate is verified byte-wise.
constexpr std::size_t HASH_TABLE_SIZE = 1024U;
constexpr std::size_t HASH_MASK       = HASH_TABLE_SIZE - 1U;
constexpr std::size_t HASH_LENGTH     = 8U;

/// Minimum verified match length before the matcher re-synchronizes.
constexpr std::size_t MIN_MATCH = 8U;

/// uint32 diffLength + uint32 extraLength + int64 seek.
constexpr std::size_t BLOCK_HEADER_SIZE = 16U;

constexpr std::uint32_t FNV_OFFSET_BASIS = 2166136261U;
constexpr std::uint32_t FNV_PRIME        = 16777619U;

constexpr std::uint8_t DIFF_TAG_ZERO    = 0x00U;
constexpr std::uint8_t DIFF_TAG_LITERAL = 0x01U;

/// Shortest zero run that is cheaper as a zero-run token than as literals.
constexpr std::size_t MIN_ZERO_RUN = 2U;

std::uint32_t hashBytes(std::uint8_t const* data)
{
    std::uint32_t hash = FNV_OFFSET_BASIS;
    for (std::size_t i = 0U; i < HASH_LENGTH; ++i)
    {
        hash = (hash ^ data[i]) * FNV_PRIME;
    }
    return hash;
}

/// Number of equal bytes of a[aPos..] and b[bPos..].
std::size_t commonLength(std::uint8_t const* a,
                         std::size_t aSize,
                         std::size_t aPos,
                         std::uint8_t const* b,
                         std::size_t bSize,
                         std::size_t bPos)
{
    std::size_t const maxLength = std::min(aSize - aPos, bSize - bPos);
    std::size_t length         = 0U;
    while ((length < maxLength) && (a[aPos + length] == b[bPos + length]))
    {
        ++length;
    }
    return length;
}

/// Bounds-checked writer for the delta output buffer.
class DeltaWriter
{
public:
    DeltaWriter(std::uint8_t* output, std::size_t capacity) : _output(output), _capacity(capacity)
    {}

    bool writeU8(std::uint8_t value)
    {
        if (_position >= _capacity)
        {
            return false;
        }
        _output[_position] = value;
        ++_position;
        return true;
    }

    bool writeU16(std::uint16_t value)
    {
        return writeU8(static_cast<std::uint8_t>(value & 0xFFU))
               && writeU8(static_cast<std::uint8_t>((value >> 8U) & 0xFFU));
    }

    bool writeU32(std::uint32_t value)
    {
        bool ok = true;
        for (std::uint8_t i = 0U; i < 4U; ++i)
        {
            ok = ok && writeU8(static_cast<std::uint8_t>((value >> (8U * i)) & 0xFFU));
        }
        return ok;
    }

    bool writeI64(std::int64_t value)
    {
        std::uint64_t const raw = static_cast<std::uint64_t>(value);
        bool ok                 = true;
        for (std::uint8_t i = 0U; i < 8U; ++i)
        {
            ok = ok && writeU8(static_cast<std::uint8_t>((raw >> (8U * i)) & 0xFFU));
        }
        return ok;
    }

    bool writeBytes(std::uint8_t const* data, std::size_t length)
    {
        if (length > (_capacity - _position))
        {
            return false;
        }
        for (std::size_t i = 0U; i < length; ++i)
        {
            _output[_position + i] = data[i];
        }
        _position += length;
        return true;
    }

    bool writeVarint(std::size_t value)
    {
        do
        {
            std::uint8_t byte = static_cast<std::uint8_t>(value & 0x7FU);
            value >>= 7U;
            if (value != 0U)
            {
                byte = static_cast<std::uint8_t>(byte | 0x80U);
            }
            if (!writeU8(byte))
            {
                return false;
            }
        } while (value != 0U);
        return true;
    }

    std::size_t position() const { return _position; }

private:
    std::uint8_t* _output;
    std::size_t _capacity;
    std::size_t _position{0U};
};

std::uint8_t diffByte(std::uint8_t const* oldData,
                      std::size_t oldAnchor,
                      std::uint8_t const* newData,
                      std::size_t newStart,
                      std::size_t offset)
{
    return static_cast<std::uint8_t>(newData[newStart + offset] - oldData[oldAnchor + offset]);
}

/// Signed distance between two positions, without unsigned wrap-around.
std::int64_t seekBetween(std::size_t from, std::size_t to)
{
    if (to >= from)
    {
        return static_cast<std::int64_t>(to - from);
    }
    return -static_cast<std::int64_t>(from - to);
}

/// Write the run-length encoded diff section for newData[newStart..] against
/// oldData[oldAnchor..].
bool writeDiffSection(DeltaWriter& writer,
                      std::uint8_t const* oldData,
                      std::size_t oldAnchor,
                      std::uint8_t const* newData,
                      std::size_t newStart,
                      std::size_t length)
{
    std::size_t pos = 0U;
    while (pos < length)
    {
        if (diffByte(oldData, oldAnchor, newData, newStart, pos) == 0U)
        {
            std::size_t run = 1U;
            while ((pos + run < length)
                   && (diffByte(oldData, oldAnchor, newData, newStart, pos + run) == 0U))
            {
                ++run;
            }
            if (run >= MIN_ZERO_RUN)
            {
                if (!writer.writeU8(DIFF_TAG_ZERO) || !writer.writeVarint(run))
                {
                    return false;
                }
                pos += run;
                continue;
            }
        }

        std::size_t const literalStart = pos;
        ++pos;
        while (pos < length)
        {
            if (diffByte(oldData, oldAnchor, newData, newStart, pos) == 0U)
            {
                std::size_t run = 1U;
                while ((pos + run < length)
                       && (diffByte(oldData, oldAnchor, newData, newStart, pos + run) == 0U))
                {
                    ++run;
                }
                if (run >= MIN_ZERO_RUN)
                {
                    break;
                }
                pos += run;
            }
            else
            {
                ++pos;
            }
        }
        std::size_t const literalLength = pos - literalStart;
        if (!writer.writeU8(DIFF_TAG_LITERAL) || !writer.writeVarint(literalLength))
        {
            return false;
        }
        for (std::size_t i = literalStart; i < pos; ++i)
        {
            if (!writer.writeU8(diffByte(oldData, oldAnchor, newData, newStart, i)))
            {
                return false;
            }
        }
    }
    return true;
}

bool writeBlock(DeltaWriter& writer,
                std::uint8_t const* oldData,
                std::uint8_t const* newData,
                std::size_t oldAnchor,
                std::size_t diffStart,
                std::size_t diffLength,
                std::size_t extraStart,
                std::size_t extraLength,
                std::int64_t seek)
{
    return writer.writeU32(static_cast<std::uint32_t>(diffLength))
           && writer.writeU32(static_cast<std::uint32_t>(extraLength)) && writer.writeI64(seek)
           && writeDiffSection(writer, oldData, oldAnchor, newData, diffStart, diffLength)
           && writer.writeBytes(newData + extraStart, extraLength);
}

bool readU8(std::uint8_t const* data, std::size_t size, std::size_t& position, std::uint8_t& value)
{
    if (position >= size)
    {
        return false;
    }
    value = data[position];
    ++position;
    return true;
}

bool readU16(std::uint8_t const* data,
             std::size_t size,
             std::size_t& position,
             std::uint16_t& value)
{
    if ((size - position) < 2U)
    {
        return false;
    }
    value = static_cast<std::uint16_t>(
        static_cast<std::uint16_t>(data[position])
        | static_cast<std::uint16_t>(static_cast<std::uint16_t>(data[position + 1U]) << 8U));
    position += 2U;
    return true;
}

bool readU32(std::uint8_t const* data,
             std::size_t size,
             std::size_t& position,
             std::uint32_t& value)
{
    if ((size - position) < 4U)
    {
        return false;
    }
    value = static_cast<std::uint32_t>(data[position])
            | (static_cast<std::uint32_t>(data[position + 1U]) << 8U)
            | (static_cast<std::uint32_t>(data[position + 2U]) << 16U)
            | (static_cast<std::uint32_t>(data[position + 3U]) << 24U);
    position += 4U;
    return true;
}

bool readI64(std::uint8_t const* data,
             std::size_t size,
             std::size_t& position,
             std::int64_t& value)
{
    if ((size - position) < 8U)
    {
        return false;
    }
    std::uint64_t raw = 0U;
    for (std::uint8_t i = 0U; i < 8U; ++i)
    {
        raw |= static_cast<std::uint64_t>(data[position + i]) << (8U * i);
    }
    position += 8U;
    value = static_cast<std::int64_t>(raw);
    return true;
}

bool readVarint(std::uint8_t const* data,
                std::size_t size,
                std::size_t& position,
                std::uint32_t& value)
{
    value = 0U;
    for (std::uint8_t i = 0U; i < 5U; ++i)
    {
        std::uint8_t byte = 0U;
        if (!readU8(data, size, position, byte))
        {
            return false;
        }
        std::uint32_t const payload = static_cast<std::uint32_t>(byte & 0x7FU);
        if ((i == 4U) && (payload > 0x0FU))
        {
            return false;
        }
        value |= payload << (7U * i);
        if ((byte & 0x80U) == 0U)
        {
            return true;
        }
    }
    return false;
}

} // namespace

Status createDelta(std::uint8_t const* oldData,
                   std::size_t oldSize,
                   std::uint8_t const* newData,
                   std::size_t newSize,
                   std::uint8_t* output,
                   std::size_t outputCapacity,
                   std::size_t& outputLength)
{
    outputLength = 0U;
    if (((oldData == nullptr) && (oldSize > 0U)) || ((newData == nullptr) && (newSize > 0U))
        || (output == nullptr))
    {
        return Status::InvalidArgument;
    }
    if ((oldSize > std::numeric_limits<std::uint32_t>::max())
        || (newSize > std::numeric_limits<std::uint32_t>::max()))
    {
        return Status::InvalidArgument;
    }

    DeltaWriter writer(output, outputCapacity);
    bool ok = writer.writeBytes(MAGIC, sizeof(MAGIC));
    ok      = ok && writer.writeU16(FORMAT_VERSION);
    ok      = ok && writer.writeU16(0U);
    ok      = ok && writer.writeU32(static_cast<std::uint32_t>(oldSize));
    ok      = ok && writer.writeU32(static_cast<std::uint32_t>(newSize));
    ok      = ok && writer.writeU32(persistence::crc32Ieee(newData, newSize));
    if (!ok)
    {
        return Status::CapacityTooSmall;
    }

    // Index the old image. Entry 0 means "empty", so positions are stored + 1.
    std::uint32_t index[HASH_TABLE_SIZE] = {};
    for (std::size_t i = 0U; (i + HASH_LENGTH) <= oldSize; ++i)
    {
        index[hashBytes(oldData + i) & HASH_MASK] = static_cast<std::uint32_t>(i + 1U);
    }

    std::size_t newPos    = 0U;
    std::size_t oldAnchor = 0U;
    std::size_t diffStart = 0U;
    std::size_t diffEnd   = 0U;

    while (newPos < newSize)
    {
        std::size_t const oldPos = oldAnchor + (diffEnd - diffStart);
        bool const inExtraRegion = newPos > diffEnd;

        if (!inExtraRegion && (oldPos < oldSize) && (oldData[oldPos] == newData[newPos]))
        {
            ++newPos;
            ++diffEnd;
            continue;
        }

        std::size_t matchPos    = 0U;
        std::size_t matchLength = 0U;
        if ((newPos + HASH_LENGTH) <= newSize)
        {
            std::uint32_t const entry = index[hashBytes(newData + newPos) & HASH_MASK];
            if (entry != 0U)
            {
                std::size_t const candidate = entry - 1U;
                std::size_t const length =
                    commonLength(oldData, oldSize, candidate, newData, newSize, newPos);
                if (length >= MIN_MATCH)
                {
                    matchPos    = candidate;
                    matchLength = length;
                }
            }
        }

        std::size_t currentLength = 0U;
        if (oldPos < oldSize)
        {
            currentLength = commonLength(oldData, oldSize, oldPos, newData, newSize, newPos);
        }

        if ((matchLength >= MIN_MATCH) && (matchLength > currentLength))
        {
            std::size_t const diffLength  = diffEnd - diffStart;
            std::size_t const extraLength = newPos - diffEnd;
            std::int64_t const seek      = seekBetween(oldAnchor + diffLength, matchPos);
            if (!writeBlock(writer,
                            oldData,
                            newData,
                            oldAnchor,
                            diffStart,
                            diffLength,
                            diffEnd,
                            extraLength,
                            seek))
            {
                return Status::CapacityTooSmall;
            }
            oldAnchor = matchPos;
            diffStart = newPos;
            diffEnd   = newPos;
            continue;
        }

        if (!inExtraRegion && (oldPos < oldSize))
        {
            // No better alignment: keep the byte in the diff region.
            ++newPos;
            ++diffEnd;
        }
        else
        {
            // Old image exhausted or already in the extra region.
            ++newPos;
        }
    }

    std::size_t const diffLength  = diffEnd - diffStart;
    std::size_t const extraLength = newPos - diffEnd;
    if ((diffLength > 0U) || (extraLength > 0U))
    {
        if (!writeBlock(writer,
                        oldData,
                        newData,
                        oldAnchor,
                        diffStart,
                        diffLength,
                        diffEnd,
                        extraLength,
                        0))
        {
            return Status::CapacityTooSmall;
        }
    }

    outputLength = writer.position();
    return Status::Ok;
}

Status applyDelta(std::uint8_t const* oldData,
                  std::size_t oldSize,
                  std::uint8_t const* delta,
                  std::size_t deltaSize,
                  std::uint8_t* output,
                  std::size_t outputCapacity,
                  std::size_t& outputLength)
{
    outputLength = 0U;
    if ((delta == nullptr) || ((oldData == nullptr) && (oldSize > 0U)))
    {
        return Status::InvalidArgument;
    }
    if (deltaSize < HEADER_SIZE)
    {
        return Status::InvalidHeader;
    }

    std::size_t position = 0U;

    for (std::size_t i = 0U; i < sizeof(MAGIC); ++i)
    {
        std::uint8_t byte = 0U;
        if (!readU8(delta, deltaSize, position, byte) || (byte != MAGIC[i]))
        {
            return Status::InvalidHeader;
        }
    }

    std::uint16_t version = 0U;
    if (!readU16(delta, deltaSize, position, version) || (version != FORMAT_VERSION))
    {
        return Status::InvalidHeader;
    }

    std::uint16_t reserved = 0U;
    if (!readU16(delta, deltaSize, position, reserved))
    {
        return Status::InvalidHeader;
    }

    std::uint32_t oldSizeField = 0U;
    std::uint32_t newSizeField = 0U;
    std::uint32_t crcField     = 0U;
    if (!readU32(delta, deltaSize, position, oldSizeField)
        || !readU32(delta, deltaSize, position, newSizeField)
        || !readU32(delta, deltaSize, position, crcField))
    {
        return Status::InvalidHeader;
    }

    if (static_cast<std::size_t>(oldSizeField) != oldSize)
    {
        return Status::InvalidHeader;
    }
    if (static_cast<std::size_t>(newSizeField) > outputCapacity)
    {
        return Status::CapacityTooSmall;
    }
    if ((newSizeField > 0U) && (output == nullptr))
    {
        return Status::InvalidArgument;
    }

    std::size_t const newSize = static_cast<std::size_t>(newSizeField);
    std::size_t outPos       = 0U;
    std::int64_t oldPos      = 0;

    while (outPos < newSize)
    {
        if ((deltaSize - position) < BLOCK_HEADER_SIZE)
        {
            return Status::CorruptDelta;
        }
        std::uint32_t diffLength  = 0U;
        std::uint32_t extraLength = 0U;
        std::int64_t seek         = 0;
        if (!readU32(delta, deltaSize, position, diffLength)
            || !readU32(delta, deltaSize, position, extraLength)
            || !readI64(delta, deltaSize, position, seek))
        {
            return Status::CorruptDelta;
        }

        if (static_cast<std::size_t>(diffLength) > (newSize - outPos))
        {
            return Status::CorruptDelta;
        }
        if (static_cast<std::size_t>(diffLength) > (oldSize - static_cast<std::size_t>(oldPos)))
        {
            return Status::CorruptDelta;
        }

        std::uint32_t remainingDiff = diffLength;
        while (remainingDiff > 0U)
        {
            std::uint8_t tag = 0U;
            if (!readU8(delta, deltaSize, position, tag))
            {
                return Status::CorruptDelta;
            }
            if (tag == DIFF_TAG_ZERO)
            {
                std::uint32_t run = 0U;
                if (!readVarint(delta, deltaSize, position, run))
                {
                    return Status::CorruptDelta;
                }
                if ((run == 0U) || (run > remainingDiff))
                {
                    return Status::CorruptDelta;
                }
                for (std::uint32_t i = 0U; i < run; ++i)
                {
                    output[outPos + i] = oldData[static_cast<std::size_t>(oldPos) + i];
                }
                outPos += run;
                oldPos += run;
                remainingDiff -= run;
            }
            else if (tag == DIFF_TAG_LITERAL)
            {
                std::uint32_t run = 0U;
                if (!readVarint(delta, deltaSize, position, run))
                {
                    return Status::CorruptDelta;
                }
                if ((run == 0U) || (run > remainingDiff) || ((deltaSize - position) < run))
                {
                    return Status::CorruptDelta;
                }
                for (std::uint32_t i = 0U; i < run; ++i)
                {
                    output[outPos + i] = static_cast<std::uint8_t>(
                        oldData[static_cast<std::size_t>(oldPos) + i] + delta[position + i]);
                }
                position += run;
                outPos += run;
                oldPos += run;
                remainingDiff -= run;
            }
            else
            {
                return Status::CorruptDelta;
            }
        }

        if (static_cast<std::size_t>(extraLength) > (newSize - outPos))
        {
            return Status::CorruptDelta;
        }
        if ((deltaSize - position) < extraLength)
        {
            return Status::CorruptDelta;
        }
        for (std::uint32_t i = 0U; i < extraLength; ++i)
        {
            output[outPos + i] = delta[position + i];
        }
        position += extraLength;
        outPos += extraLength;

        // oldPos + seek with overflow detection; the result must stay inside
        // the old image because the next block reads from there.
        constexpr std::int64_t MAX = std::numeric_limits<std::int64_t>::max();
        constexpr std::int64_t MIN = std::numeric_limits<std::int64_t>::min();
        if (((seek > 0) && (oldPos > (MAX - seek))) || ((seek < 0) && (oldPos < (MIN - seek))))
        {
            return Status::CorruptDelta;
        }
        oldPos += seek;
        if ((oldPos < 0) || (oldPos > static_cast<std::int64_t>(oldSize)))
        {
            return Status::CorruptDelta;
        }
    }

    if (position != deltaSize)
    {
        return Status::CorruptDelta;
    }

    if (persistence::crc32Ieee(output, newSize) != crcField)
    {
        return Status::CrcMismatch;
    }

    outputLength = newSize;
    return Status::Ok;
}

} // namespace deltaupdate
