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

#include <updateverify/IRollbackCounterStorage.h>

#include <cstdint>

namespace updateverify
{

/**
 * Volatile anti-rollback counter storage for tests and simulations.
 *
 * Read and write failures can be injected to exercise the error paths of
 * UpdateVerifier. A real device must use a persistent, tamper-resistant
 * implementation instead.
 */
class InMemoryRollbackCounterStorage : public IRollbackCounterStorage
{
public:
    InMemoryRollbackCounterStorage() = default;
    explicit InMemoryRollbackCounterStorage(uint32_t initialCounter);

    bool read(uint32_t& counter) override;
    bool write(uint32_t counter) override;

    uint32_t getCounter() const { return _counter; }

    /// Number of successful writes, used by tests to prove that a rejected
    /// update does not advance the counter.
    uint32_t getWriteCount() const { return _writeCount; }

    void setReadFails(bool fails) { _readFails = fails; }

    void setWriteFails(bool fails) { _writeFails = fails; }

private:
    uint32_t _counter{0U};
    uint32_t _writeCount{0U};
    bool _readFails{false};
    bool _writeFails{false};
};

} // namespace updateverify
