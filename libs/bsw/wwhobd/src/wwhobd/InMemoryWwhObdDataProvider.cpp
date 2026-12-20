/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <wwhobd/InMemoryWwhObdDataProvider.h>

namespace wwhobd
{

etl::span<uint8_t const> InMemoryWwhObdDataProvider::getDidData(uint16_t did) const
{
    auto const it = _didData.find(did);
    if (it == _didData.end())
    {
        return {};
    }
    return etl::span<uint8_t const>(it->second.data(), it->second.size());
}

void InMemoryWwhObdDataProvider::setDidData(uint16_t did, std::vector<uint8_t> const& data)
{
    _didData[did] = data;
}

void InMemoryWwhObdDataProvider::setDidString(uint16_t did, std::string const& text)
{
    _didData[did] = std::vector<uint8_t>(text.begin(), text.end());
}

void InMemoryWwhObdDataProvider::clearDidData(uint16_t did) { _didData.erase(did); }

} // namespace wwhobd
