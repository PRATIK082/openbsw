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
#include <map>
#include <string>
#include <vector>

#include <wwhobd/IWwhObdDataProvider.h>

namespace wwhobd
{

/// In-memory IWwhObdDataProvider for tests and simulations.
class InMemoryWwhObdDataProvider : public IWwhObdDataProvider
{
public:
    etl::span<uint8_t const> getDidData(uint16_t did) const override;

    void setDidData(uint16_t did, std::vector<uint8_t> const& data);

    /// Convenience setter for ASCII DID values such as the VIN.
    void setDidString(uint16_t did, std::string const& text);

    void clearDidData(uint16_t did);

private:
    std::map<uint16_t, std::vector<uint8_t>> _didData{};
};

} // namespace wwhobd
