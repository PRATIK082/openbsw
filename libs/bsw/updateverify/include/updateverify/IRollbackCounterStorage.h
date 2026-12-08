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

#include <cstdint>

namespace updateverify
{

/**
 * Storage for the highest accepted anti-rollback counter.
 *
 * Production implementations back this with tamper-resistant non-volatile
 * memory (e.g. a persistence block or a secure element). UpdateVerifier only
 * writes a new counter after the manifest, image hash and signature were all
 * accepted.
 */
class IRollbackCounterStorage
{
public:
    virtual ~IRollbackCounterStorage() = default;

    /// Read the currently stored counter.
    /// \return false if the counter cannot be read.
    virtual bool read(uint32_t& counter) = 0;

    /// Persist \p counter as the new highest accepted value.
    /// \return false if the counter cannot be written.
    virtual bool write(uint32_t counter) = 0;
};

} // namespace updateverify
