/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <keym/KeyM.h>

#include <persistence/Crc.h>

#include <cstring>

namespace keym
{
namespace
{
constexpr uint8_t RECORD_MAGIC_0 = 0x4BU; // 'K'
constexpr uint8_t RECORD_MAGIC_1 = 0x4DU; // 'M'
constexpr uint8_t RECORD_FORMAT  = 0x01U;

constexpr uint16_t HEADER_SIZE = 10U;
constexpr uint16_t CRC_SIZE    = 4U;
constexpr uint16_t MAX_RECORD_SIZE = HEADER_SIZE + MAX_KEY_SIZE + CRC_SIZE;

uint16_t readUint16(uint8_t const* data)
{
    return static_cast<uint16_t>((static_cast<uint16_t>(data[0]) << 8U) | data[1]);
}

void writeUint16(uint8_t* data, uint16_t value)
{
    data[0] = static_cast<uint8_t>(value >> 8U);
    data[1] = static_cast<uint8_t>(value & 0xFFU);
}

uint32_t readUint32(uint8_t const* data)
{
    return (static_cast<uint32_t>(data[0]) << 24U) | (static_cast<uint32_t>(data[1]) << 16U)
           | (static_cast<uint32_t>(data[2]) << 8U) | static_cast<uint32_t>(data[3]);
}

void writeUint32(uint8_t* data, uint32_t value)
{
    data[0] = static_cast<uint8_t>(value >> 24U);
    data[1] = static_cast<uint8_t>(value >> 16U);
    data[2] = static_cast<uint8_t>(value >> 8U);
    data[3] = static_cast<uint8_t>(value & 0xFFU);
}

bool isSupportedKeyType(csm::KeyType type)
{
    return (type == csm::KeyType::Aes128) || (type == csm::KeyType::HmacSha256);
}
} // namespace

KeyM& KeyM::instance()
{
    static KeyM instance;
    return instance;
}

void KeyM::init(IKeyStorage& storage, csm::ICryptoService& crypto)
{
    _storage = &storage;
    _crypto  = &crypto;
    for (Entry& entry : _entries)
    {
        entry = Entry{};
    }
}

KeyM::Entry* KeyM::findEntry(uint16_t id)
{
    for (Entry& entry : _entries)
    {
        if (entry.used && (entry.info.id == id))
        {
            return &entry;
        }
    }
    return nullptr;
}

KeyM::Entry const* KeyM::findEntry(uint16_t id) const
{
    for (Entry const& entry : _entries)
    {
        if (entry.used && (entry.info.id == id))
        {
            return &entry;
        }
    }
    return nullptr;
}

KeyM::Entry* KeyM::findEntry(csm::KeyHandle const& handle)
{
    for (Entry& entry : _entries)
    {
        if (entry.used && (entry.handle == handle))
        {
            return &entry;
        }
    }
    return nullptr;
}

KeyM::Entry& KeyM::allocateEntry(uint16_t id)
{
    Entry* existing = findEntry(id);
    if (existing != nullptr)
    {
        return *existing;
    }
    for (Entry& entry : _entries)
    {
        if (!entry.used)
        {
            entry      = Entry{};
            entry.used = true;
            entry.info.id = id;
            return entry;
        }
    }
    // All slots are in use: recycle the first one.
    Entry& entry = _entries[0];
    entry        = Entry{};
    entry.used   = true;
    entry.info.id = id;
    return entry;
}

uint16_t KeyM::encode(
    uint16_t id,
    csm::KeyType type,
    uint16_t version,
    uint8_t const* key,
    uint16_t keyLength,
    uint8_t* record,
    uint16_t recordCapacity)
{
    uint16_t const total = static_cast<uint16_t>(HEADER_SIZE + keyLength + CRC_SIZE);
    if ((record == nullptr) || (recordCapacity < total))
    {
        return 0U;
    }

    record[0] = RECORD_MAGIC_0;
    record[1] = RECORD_MAGIC_1;
    record[2] = RECORD_FORMAT;
    record[3] = static_cast<uint8_t>(type);
    writeUint16(&record[4], id);
    writeUint16(&record[6], version);
    writeUint16(&record[8], keyLength);
    if (keyLength > 0U)
    {
        (void)std::memcpy(&record[HEADER_SIZE], key, keyLength);
    }

    uint32_t const crc
        = persistence::crc32Ieee(record, static_cast<size_t>(HEADER_SIZE) + keyLength);
    writeUint32(&record[HEADER_SIZE + keyLength], crc);
    return total;
}

Result KeyM::decode(
    uint8_t const* record, uint16_t length, KeyInfo& info, uint8_t* key, uint16_t keyCapacity)
{
    info = KeyInfo{};
    if ((record == nullptr) || (length < (HEADER_SIZE + CRC_SIZE)))
    {
        return Result::StorageError;
    }
    if ((record[0] != RECORD_MAGIC_0) || (record[1] != RECORD_MAGIC_1))
    {
        return Result::StorageError;
    }
    if (record[2] != RECORD_FORMAT)
    {
        return Result::StorageError;
    }

    uint16_t const keyLength = readUint16(&record[8]);
    if ((keyLength == 0U) || (keyLength > MAX_KEY_SIZE)
        || (length < static_cast<uint16_t>(HEADER_SIZE + keyLength + CRC_SIZE)))
    {
        return Result::StorageError;
    }

    uint32_t const storedCrc = readUint32(&record[HEADER_SIZE + keyLength]);
    uint32_t const crc
        = persistence::crc32Ieee(record, static_cast<size_t>(HEADER_SIZE) + keyLength);

    info.id      = readUint16(&record[4]);
    info.version = readUint16(&record[6]);
    info.length  = keyLength;
    info.type    = static_cast<csm::KeyType>(record[3]);

    if (storedCrc != crc)
    {
        info.state = KeyState::Invalid;
        return Result::StorageError;
    }

    info.state = KeyState::Provisioned;
    if (key != nullptr)
    {
        if (keyCapacity < keyLength)
        {
            return Result::BufferTooSmall;
        }
        (void)std::memcpy(key, &record[HEADER_SIZE], keyLength);
    }
    return Result::Ok;
}

Result KeyM::provision(uint16_t id, csm::KeyType type, uint8_t const* key, uint16_t length)
{
    if (_storage == nullptr)
    {
        return Result::NotInitialized;
    }
    if ((id == 0U) || (key == nullptr) || (length == 0U) || (length > MAX_KEY_SIZE)
        || !isSupportedKeyType(type))
    {
        return Result::InvalidArgument;
    }

    KeyInfo existing;
    if (getInfo(id, existing) == Result::Ok)
    {
        return Result::AlreadyExists;
    }

    uint8_t record[MAX_RECORD_SIZE];
    uint16_t const recordLength
        = encode(id, type, 1U, key, length, record, sizeof(record));
    if ((recordLength == 0U) || !_storage->write(id, record, recordLength))
    {
        return Result::StorageError;
    }
    return Result::Ok;
}

Result KeyM::update(uint16_t id, uint8_t const* key, uint16_t length)
{
    if (_storage == nullptr)
    {
        return Result::NotInitialized;
    }
    if ((key == nullptr) || (length == 0U) || (length > MAX_KEY_SIZE))
    {
        return Result::InvalidArgument;
    }

    uint8_t stored[MAX_RECORD_SIZE];
    uint16_t storedLength = 0U;
    if (!_storage->read(id, stored, sizeof(stored), storedLength))
    {
        return Result::NotFound;
    }

    KeyInfo info;
    if (decode(stored, storedLength, info, nullptr, 0U) != Result::Ok)
    {
        return Result::NotFound;
    }
    if (info.length != length)
    {
        return Result::InvalidArgument;
    }

    Entry* const entry = findEntry(id);
    if ((entry != nullptr) && entry->handle.id != 0U)
    {
        (void)release(entry->handle);
    }

    uint16_t const version = static_cast<uint16_t>(info.version + 1U);
    uint8_t record[MAX_RECORD_SIZE];
    uint16_t const recordLength
        = encode(id, info.type, version, key, length, record, sizeof(record));
    if ((recordLength == 0U) || !_storage->write(id, record, recordLength))
    {
        return Result::StorageError;
    }
    return Result::Ok;
}

Result KeyM::erase(uint16_t id)
{
    if (_storage == nullptr)
    {
        return Result::NotInitialized;
    }

    Entry* const entry = findEntry(id);
    if ((entry != nullptr) && entry->handle.id != 0U)
    {
        (void)release(entry->handle);
    }
    if (entry != nullptr)
    {
        *entry = Entry{};
    }

    if (!_storage->erase(id))
    {
        return Result::StorageError;
    }
    return Result::Ok;
}

Result KeyM::getInfo(uint16_t id, KeyInfo& info) const
{
    if (_storage == nullptr)
    {
        return Result::NotInitialized;
    }

    uint8_t record[MAX_RECORD_SIZE];
    uint16_t length = 0U;
    if (!_storage->read(id, record, sizeof(record), length))
    {
        info = KeyInfo{};
        info.id = id;
        return Result::NotFound;
    }

    KeyInfo decoded;
    Result const result = decode(record, length, decoded, nullptr, 0U);
    info                = decoded;
    info.id             = id;
    if (result != Result::Ok)
    {
        info.state = KeyState::Invalid;
        return Result::StorageError;
    }
    return Result::Ok;
}

Result KeyM::load(uint16_t id, csm::KeyHandle& handle)
{
    if ((_storage == nullptr) || (_crypto == nullptr))
    {
        return Result::NotInitialized;
    }

    Entry* const entry = findEntry(id);
    if ((entry != nullptr) && (entry->handle.id != 0U))
    {
        handle = entry->handle;
        return Result::Ok;
    }

    uint8_t record[MAX_RECORD_SIZE];
    uint16_t length = 0U;
    if (!_storage->read(id, record, sizeof(record), length))
    {
        return Result::NotFound;
    }

    KeyInfo info;
    uint8_t key[MAX_KEY_SIZE];
    Result const result = decode(record, length, info, key, sizeof(key));
    if (result != Result::Ok)
    {
        return result;
    }

    csm::KeyHandle const imported = _crypto->importKey(info.type, key, info.length);
    if (imported.id == 0U)
    {
        return Result::StorageError;
    }

    Entry& slot = allocateEntry(id);
    slot.info   = info;
    slot.handle = imported;
    handle      = imported;
    return Result::Ok;
}

Result KeyM::release(csm::KeyHandle const& handle)
{
    if ((_storage == nullptr) || (_crypto == nullptr))
    {
        return Result::NotInitialized;
    }

    Entry* const entry = findEntry(handle);
    if (entry == nullptr)
    {
        return Result::NotFound;
    }

    if (!_crypto->destroyKey(handle))
    {
        return Result::StorageError;
    }
    entry->handle = csm::KeyHandle{};
    return Result::Ok;
}

} // namespace keym
