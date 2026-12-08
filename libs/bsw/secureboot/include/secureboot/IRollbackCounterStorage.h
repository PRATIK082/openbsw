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

namespace secureboot
{

/// Persistent storage for the minimum accepted anti-rollback counter.
class IRollbackCounterStorage
{
public:
    virtual ~IRollbackCounterStorage() = default;

    /// Read the minimum accepted anti-rollback counter.
    /// \return false if the counter could not be read.
    virtual bool read(std::uint32_t& counter) = 0;

    /// Persist the minimum accepted anti-rollback counter.
    /// \return false if the counter could not be written.
    virtual bool write(std::uint32_t counter) = 0;
};

} // namespace secureboot
