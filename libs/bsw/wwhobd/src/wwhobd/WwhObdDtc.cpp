/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <wwhobd/WwhObdDtc.h>

namespace wwhobd
{
namespace
{

uint32_t clampSpn(uint32_t spn) { return (spn > MAX_SPN) ? MAX_SPN : spn; }

uint8_t clampFmi(uint8_t fmi) { return (fmi > MAX_FMI) ? MAX_FMI : fmi; }

uint8_t clampOccurrenceCount(uint8_t occurrenceCount)
{
    return (occurrenceCount > MAX_OCCURRENCE_COUNT) ? MAX_OCCURRENCE_COUNT : occurrenceCount;
}

} // namespace

bool encode(WwhObdDtc const& dtc, etl::span<uint8_t> out)
{
    if (out.size() < WWH_OBD_DTC_SIZE)
    {
        return false;
    }
    uint32_t const spn            = clampSpn(dtc.spn);
    uint8_t const fmi             = clampFmi(dtc.fmi);
    uint8_t const occurrenceCount = clampOccurrenceCount(dtc.occurrenceCount);
    out[0]                        = static_cast<uint8_t>((spn >> 11U) & 0xFFU);
    out[1]                        = static_cast<uint8_t>((spn >> 3U) & 0xFFU);
    out[2]                        = static_cast<uint8_t>(((spn & 0x07U) << 5U) | fmi);
    out[3]                        = static_cast<uint8_t>(occurrenceCount << 1U);
    return true;
}

bool decode(etl::span<uint8_t const> in, WwhObdDtc& dtc)
{
    if (in.size() < WWH_OBD_DTC_SIZE)
    {
        return false;
    }
    WwhObdDtc decoded{};
    decoded.spn = (static_cast<uint32_t>(in[0]) << 11U) | (static_cast<uint32_t>(in[1]) << 3U)
                  | (static_cast<uint32_t>(in[2]) >> 5U);
    decoded.fmi             = static_cast<uint8_t>(in[2] & 0x1FU);
    decoded.occurrenceCount = static_cast<uint8_t>(in[3] >> 1U);
    dtc                     = decoded;
    return true;
}

uint32_t toLegacyDtc(WwhObdDtc const& dtc) { return (clampSpn(dtc.spn) << 5U) | clampFmi(dtc.fmi); }

WwhObdDtc fromLegacyDtc(uint32_t legacyDtc)
{
    WwhObdDtc dtc{};
    dtc.spn             = (legacyDtc >> 5U) & MAX_SPN;
    dtc.fmi             = static_cast<uint8_t>(legacyDtc & MAX_FMI);
    dtc.occurrenceCount = 0U;
    return dtc;
}

} // namespace wwhobd
