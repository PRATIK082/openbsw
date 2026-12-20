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

#include <cstddef>
#include <cstdint>

#include <etl/span.h>

namespace wwhobd
{

/// Size of the WWH-OBD 4 byte DTC representation (ISO 27145-3).
static constexpr size_t WWH_OBD_DTC_SIZE = 4U;

/// Size of the legacy ISO 14229 24 bit DTC representation.
static constexpr size_t LEGACY_DTC_SIZE = 3U;

/// Maximum value of the 19 bit suspect parameter number.
static constexpr uint32_t MAX_SPN = 0x7FFFFU;

/// Maximum value of the 5 bit failure mode indicator.
static constexpr uint8_t MAX_FMI = 0x1FU;

/// Maximum value of the 7 bit occurrence counter.
static constexpr uint8_t MAX_OCCURRENCE_COUNT = 0x7FU;

/**
 * WWH-OBD diagnostic trouble code (4 byte representation).
 *
 * The 4 byte representation uses the SAE J1939-73 DTC layout: a 19 bit
 * suspect parameter number (SPN), a 5 bit failure mode indicator (FMI), a
 * 7 bit occurrence counter (OC) and the SPN conversion method bit. The
 * conversion method bit is not modelled and is encoded as 0.
 */
struct WwhObdDtc
{
    /// Suspect parameter number (19 bits).
    uint32_t spn{0U};
    /// Failure mode indicator (5 bits).
    uint8_t fmi{0U};
    /// Occurrence counter (7 bits).
    uint8_t occurrenceCount{0U};
};

inline bool operator==(WwhObdDtc const& lhs, WwhObdDtc const& rhs)
{
    return (lhs.spn == rhs.spn) && (lhs.fmi == rhs.fmi)
           && (lhs.occurrenceCount == rhs.occurrenceCount);
}

inline bool operator!=(WwhObdDtc const& lhs, WwhObdDtc const& rhs) { return !(lhs == rhs); }

/**
 * Encode a DTC into its 4 byte wire representation (big endian).
 *
 * Fields exceeding their bit width are truncated to the maximum value.
 *
 * \param[in] dtc DTC to encode.
 * \param[out] out Destination buffer, at least WWH_OBD_DTC_SIZE bytes.
 * \return false when \p out is smaller than WWH_OBD_DTC_SIZE, nothing is
 *         written in that case.
 */
bool encode(WwhObdDtc const& dtc, etl::span<uint8_t> out);

/**
 * Decode a 4 byte wire representation.
 *
 * \param[in] in Source buffer, at least WWH_OBD_DTC_SIZE bytes.
 * \param[out] dtc Decoded DTC.
 * \return false when \p in is smaller than WWH_OBD_DTC_SIZE, \p dtc is left
 *         unchanged in that case.
 */
bool decode(etl::span<uint8_t const> in, WwhObdDtc& dtc);

/**
 * Convert to the legacy 24 bit ISO 14229 DTC representation.
 *
 * The 24 bit value is the first three bytes of the 4 byte representation:
 * the 19 bit SPN followed by the 5 bit FMI. The occurrence counter has no
 * legacy equivalent and is dropped.
 */
uint32_t toLegacyDtc(WwhObdDtc const& dtc);

/**
 * Convert from the legacy 24 bit ISO 14229 DTC representation.
 *
 * The occurrence counter is not part of the legacy representation and is set
 * to 0.
 */
WwhObdDtc fromLegacyDtc(uint32_t legacyDtc);

} // namespace wwhobd
