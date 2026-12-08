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
 * \ingroup wwhobd
 */

#pragma once

#include <cstdint>

#include <etl/span.h>

namespace wwhobd
{

/// DID 0xF186: Active diagnostic session.
static constexpr uint16_t DID_ACTIVE_DIAGNOSTIC_SESSION = 0xF186U;

/// DID 0xF187: Vehicle manufacturer spare part number.
static constexpr uint16_t DID_SPARE_PART_NUMBER = 0xF187U;

/// DID 0xF18C: ECU serial number.
static constexpr uint16_t DID_ECU_SERIAL_NUMBER = 0xF18CU;

/// DID 0xF190: Vehicle identification number (VIN).
static constexpr uint16_t DID_VIN = 0xF190U;

/**
 * Source of DID values for the WWH-OBD service handler.
 *
 * Implementations must keep the returned memory valid until the next update
 * or for the lifetime of the provider. An empty span signals that the DID is
 * not supported.
 */
class IWwhObdDataProvider
{
public:
    virtual ~IWwhObdDataProvider() = default;

    /// Look up the value of DID \p did.
    /// \return Value bytes, or an empty span when the DID is not supported.
    virtual etl::span<uint8_t const> getDidData(uint16_t did) const = 0;
};

} // namespace wwhobd
