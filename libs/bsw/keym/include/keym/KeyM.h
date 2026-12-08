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
 * \ingroup keym
 */

#pragma once

#include <csm/Csm.h>

#include <cstddef>
#include <cstdint>

namespace keym
{

static constexpr size_t MAX_KEYS     = 16U;
static constexpr size_t MAX_KEY_SIZE = 64U;

/// Result of a key management operation.
enum class Result : uint8_t
{
    Ok,
    NotInitialized,
    NotFound,
    InvalidArgument,
    StorageError,
    BufferTooSmall,
    AlreadyExists
};

enum class KeyState : uint8_t
{
    Empty,
    Provisioned,
    Invalid
};

/// Metadata of a stored key.
struct KeyInfo
{
    uint16_t id{0U};
    KeyState state{KeyState::Empty};
    csm::KeyType type{csm::KeyType::Aes128};
    uint16_t version{0U};
    uint16_t length{0U};
};

/// Storage backend for key records. Production uses NvM/Persistence, tests
/// use an in-memory implementation.
class IKeyStorage
{
public:
    virtual ~IKeyStorage() = default;

    /// Read the raw record stored for \p id.
    /// \return false if no record exists or it cannot be read.
    virtual bool read(uint16_t id, uint8_t* data, uint16_t capacity, uint16_t& length) = 0;

    virtual bool write(uint16_t id, uint8_t const* data, uint16_t length) = 0;

    virtual bool erase(uint16_t id) = 0;
};

/**
 * Key and certificate storage with load/store/rotate/erase semantics.
 *
 * Keys are persisted through an IKeyStorage backend (NvM-backed in
 * production) and imported into the crypto service on demand.
 *
 * \req SYS-CRYPTO-006 Persistent key storage with load/store/rotate/erase.
 * \req SYS-CRYPTO-007 Key metadata (type, version, state) survives a restart.
 * \trace TEST: KeyMTest (libs/bsw/keym/test)
 */
class KeyM
{
public:
    KeyM() = default;

    KeyM(KeyM const&)            = delete;
    KeyM& operator=(KeyM const&) = delete;

    static KeyM& instance();

    /// Bind the storage backend and the crypto service used for key import.
    void init(IKeyStorage& storage, csm::ICryptoService& crypto);

    bool isInitialized() const { return _storage != nullptr; }

    /// Store a new key. Fails with AlreadyExists if a valid record exists.
    Result provision(uint16_t id, csm::KeyType type, uint8_t const* key, uint16_t length);

    /// Replace an existing key, incrementing its version.
    Result update(uint16_t id, uint8_t const* key, uint16_t length);

    /// Remove a key from storage and release it from the crypto service.
    Result erase(uint16_t id);

    /// Read the metadata of \p id from storage.
    Result getInfo(uint16_t id, KeyInfo& info) const;

    /// Import \p id into the crypto service and return its handle.
    Result load(uint16_t id, csm::KeyHandle& handle);

    /// Release a handle previously returned by load().
    Result release(csm::KeyHandle const& handle);

private:
    struct Entry
    {
        bool used{false};
        KeyInfo info{};
        csm::KeyHandle handle{};
    };

    Entry* findEntry(uint16_t id);
    Entry const* findEntry(uint16_t id) const;
    Entry* findEntry(csm::KeyHandle const& handle);
    Entry& allocateEntry(uint16_t id);

    static Result decode(
        uint8_t const* record, uint16_t length, KeyInfo& info, uint8_t* key, uint16_t keyCapacity);
    static uint16_t encode(
        uint16_t id,
        csm::KeyType type,
        uint16_t version,
        uint8_t const* key,
        uint16_t keyLength,
        uint8_t* record,
        uint16_t recordCapacity);

    IKeyStorage* _storage{nullptr};
    csm::ICryptoService* _crypto{nullptr};
    Entry _entries[MAX_KEYS]{};
};

} // namespace keym
