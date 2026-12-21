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
 * \ingroup someip
 * \req SYS-MW-004 SOME/IP service discovery codec and registry.
 * \trace TEST: ServiceDiscoveryTest (libs/bsw/someip/test)
 */
#pragma once

#include "someip/Types.h"

#include <etl/span.h>
#include <etl/string.h>
#include <etl/string_view.h>
#include <etl/vector.h>

#include <cstddef>
#include <cstdint>

namespace someip
{

/// Size of one service discovery entry on the wire.
constexpr std::size_t SD_ENTRY_SIZE = 16U;

/// Service discovery entry types.
enum class SdEntryType : std::uint8_t
{
    OfferService           = 0x00,
    FindService            = 0x01,
    SubscribeEventgroup    = 0x06,
    SubscribeEventgroupAck = 0x07,
};

/// Service discovery entry (16 bytes on the wire).
/// The reboot/unicast flags are carried by SdMessage, as defined by SOME/IP-SD.
struct SdEntry
{
    SdEntryType type           = SdEntryType::OfferService;
    std::uint16_t serviceId    = 0U;
    std::uint16_t instanceId   = 0U;
    std::uint8_t majorVersion  = 0U;
    /// 24 bit on the wire; 0 means "stop offering" for offer entries.
    std::uint32_t ttl          = 0U;
    std::uint32_t minorVersion = 0U;
    std::uint8_t index1        = 0U;
    std::uint8_t index2        = 0U;
    std::uint8_t options1      = 0U;
    std::uint8_t options2      = 0U;
};

/// Service discovery option types.
enum class SdOptionType : std::uint8_t
{
    Configuration = 0x01,
    Ipv4Endpoint  = 0x04,
    Ipv6Endpoint  = 0x06,
};

/// A service discovery option (endpoint or configuration).
class SdOption
{
public:
    static constexpr std::size_t MAX_CONFIGURATION_LENGTH = 64U;

    /// Text longer than MAX_CONFIGURATION_LENGTH is truncated.
    static SdOption fromConfiguration(etl::string_view text);
    static SdOption fromIpv4Endpoint(Ipv4Endpoint const& endpoint);
    static SdOption fromIpv6Endpoint(Ipv6Endpoint const& endpoint);

    SdOptionType type() const { return type_; }

    Ipv4Endpoint const& ipv4Endpoint() const { return ipv4Endpoint_; }

    Ipv6Endpoint const& ipv6Endpoint() const { return ipv6Endpoint_; }

    etl::string_view configuration() const
    {
        return etl::string_view(configuration_.data(), configuration_.size());
    }

    /// Size of the option payload (without type/length header and padding).
    std::size_t payloadSize() const;
    /// Size on the wire including type/length header and 4-byte padding.
    std::size_t encodedSize() const;

private:
    SdOption() = default;

    SdOptionType type_ = SdOptionType::Configuration;
    Ipv4Endpoint ipv4Endpoint_{};
    Ipv6Endpoint ipv6Endpoint_{};
    etl::string<MAX_CONFIGURATION_LENGTH> configuration_{};
};

/// A SOME/IP-SD payload (flags, entries and options).
/// The SOME/IP header is handled by someip::encode/decode.
class SdMessage
{
public:
    static constexpr std::size_t MAX_ENTRIES   = 16U;
    static constexpr std::size_t MAX_OPTIONS   = 16U;
    static constexpr std::uint8_t FLAG_REBOOT  = 0x80U;
    static constexpr std::uint8_t FLAG_UNICAST = 0x40U;

    bool isReboot() const { return (flags_ & FLAG_REBOOT) != 0U; }

    void setReboot(bool const value)
    {
        flags_ = value ? static_cast<std::uint8_t>(flags_ | FLAG_REBOOT)
                       : static_cast<std::uint8_t>(flags_ & ~FLAG_REBOOT);
    }

    bool isUnicast() const { return (flags_ & FLAG_UNICAST) != 0U; }

    void setUnicast(bool const value)
    {
        flags_ = value ? static_cast<std::uint8_t>(flags_ | FLAG_UNICAST)
                       : static_cast<std::uint8_t>(flags_ & ~FLAG_UNICAST);
    }

    std::uint8_t flags() const { return flags_; }

    void setFlags(std::uint8_t const flags) { flags_ = flags; }

    Status addEntry(SdEntry const& entry);
    Status addOption(SdOption const& option);

    /// Appends an entry and its option runs. The entry's index/count fields
    /// are filled in from the current options array.
    Status addEntryWithOptions(
        SdEntry entry,
        etl::span<SdOption const> options1,
        etl::span<SdOption const> options2 = etl::span<SdOption const>());

    etl::vector<SdEntry, MAX_ENTRIES> const& entries() const { return entries_; }

    etl::vector<SdOption, MAX_OPTIONS> const& options() const { return options_; }

    /// Encoded size of the SD payload in bytes (including alignment padding).
    std::size_t encodedSize() const;

    /// Encodes flags, entries and options into \p buffer.
    /// \param[out] written Number of bytes written on success, 0 otherwise.
    Status encode(std::uint8_t* buffer, std::size_t bufferSize, std::size_t& written) const;

    /// Decodes a complete SD payload from \p buffer.
    Status decode(std::uint8_t const* buffer, std::size_t bufferSize);

    void clear();

private:
    std::uint8_t flags_ = 0U;
    etl::vector<SdEntry, MAX_ENTRIES> entries_;
    etl::vector<SdOption, MAX_OPTIONS> options_;
};

} // namespace someip
