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

#include <cstdint>

#include <secureboot/IRollbackCounterStorage.h>

namespace secureboot
{

/// Volatile anti-rollback counter storage, intended for unit tests only.
class InMemoryRollbackCounterStorage final : public IRollbackCounterStorage
{
public:
    explicit InMemoryRollbackCounterStorage(std::uint32_t counter = 0U) : _counter(counter) {}

    bool read(std::uint32_t& counter) override
    {
        counter = _counter;
        return true;
    }

    bool write(std::uint32_t counter) override
    {
        _counter = counter;
        return true;
    }

    /// Current stored counter.
    std::uint32_t value() const { return _counter; }

private:
    std::uint32_t _counter;
};

} // namespace secureboot
