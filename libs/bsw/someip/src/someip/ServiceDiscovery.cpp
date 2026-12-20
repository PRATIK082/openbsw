/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include "someip/ServiceDiscovery.h"

#include "ByteOrder.h"

namespace someip
{

namespace
{

constexpr std::size_t SD_FLAGS_AND_RESERVED_SIZE = 4U;
constexpr std::size_t SD_LENGTH_FIELD_SIZE       = 4U;
constexpr std::size_t SD_OPTION_HEADER_SIZE      = 3U;

constexpr std::size_t IPv4_ENDPOINT_OPTION_PAYLOAD_SIZE = 9U;
constexpr std::size_t IPv6_ENDPOINT_OPTION_PAYLOAD_SIZE = 21U;

constexpr std::uint32_t SD_TTL_MASK = 0xFFFFFFU;

bool isValidEntryType(SdEntryType const type)
{
    switch (type)
    {
        case SdEntryType::OfferService:
        case SdEntryType::FindService:
        case SdEntryType::SubscribeEventgroup:
        case SdEntryType::SubscribeEventgroupAck: return true;
    }
    return false;
}

bool isValidOptionType(SdOptionType const type)
{
    switch (type)
    {
        case SdOptionType::Configuration:
        case SdOptionType::Ipv4Endpoint:
        case SdOptionType::Ipv6Endpoint:  return true;
    }
    return false;
}

std::size_t paddingFor(std::size_t const length) { return (4U - (length % 4U)) % 4U; }

std::size_t writeOption(std::uint8_t* const buffer, SdOption const& option)
{
    buffer[0] = static_cast<std::uint8_t>(option.type());
    detail::writeU16(&buffer[1], static_cast<std::uint16_t>(option.payloadSize()));
    std::size_t offset = SD_OPTION_HEADER_SIZE;

    switch (option.type())
    {
        case SdOptionType::Configuration:
        {
            buffer[offset] = 0U; // reserved
            ++offset;
            etl::string_view const text = option.configuration();
            for (std::size_t i = 0U; i < text.size(); ++i)
            {
                buffer[offset + i] = static_cast<std::uint8_t>(text[i]);
            }
            offset += text.size();
            break;
        }
        case SdOptionType::Ipv4Endpoint:
        {
            Ipv4Endpoint const& endpoint = option.ipv4Endpoint();
            buffer[offset]               = 0U; // reserved
            ++offset;
            for (std::size_t i = 0U; i < endpoint.address.size(); ++i)
            {
                buffer[offset + i] = endpoint.address[i];
            }
            offset += endpoint.address.size();
            buffer[offset] = 0U; // reserved
            ++offset;
            buffer[offset] = endpoint.l4Protocol;
            ++offset;
            detail::writeU16(&buffer[offset], endpoint.port);
            offset += 2U;
            break;
        }
        case SdOptionType::Ipv6Endpoint:
        {
            Ipv6Endpoint const& endpoint = option.ipv6Endpoint();
            buffer[offset]               = 0U; // reserved
            ++offset;
            for (std::size_t i = 0U; i < endpoint.address.size(); ++i)
            {
                buffer[offset + i] = endpoint.address[i];
            }
            offset += endpoint.address.size();
            buffer[offset] = 0U; // reserved
            ++offset;
            buffer[offset] = endpoint.l4Protocol;
            ++offset;
            detail::writeU16(&buffer[offset], endpoint.port);
            offset += 2U;
            break;
        }
    }

    std::size_t const pad = paddingFor(offset);
    for (std::size_t i = 0U; i < pad; ++i)
    {
        buffer[offset + i] = 0U;
    }
    return offset + pad;
}

} // namespace

SdOption SdOption::fromConfiguration(etl::string_view const text)
{
    SdOption option;
    option.type_ = SdOptionType::Configuration;
    if (text.size() > 0U)
    {
        // etl::string truncates to its capacity.
        option.configuration_.assign(text.data(), text.size());
    }
    return option;
}

SdOption SdOption::fromIpv4Endpoint(Ipv4Endpoint const& endpoint)
{
    SdOption option;
    option.type_         = SdOptionType::Ipv4Endpoint;
    option.ipv4Endpoint_ = endpoint;
    return option;
}

SdOption SdOption::fromIpv6Endpoint(Ipv6Endpoint const& endpoint)
{
    SdOption option;
    option.type_         = SdOptionType::Ipv6Endpoint;
    option.ipv6Endpoint_ = endpoint;
    return option;
}

std::size_t SdOption::payloadSize() const
{
    switch (type_)
    {
        case SdOptionType::Configuration: return 1U + configuration_.size();
        case SdOptionType::Ipv4Endpoint:  return IPv4_ENDPOINT_OPTION_PAYLOAD_SIZE;
        case SdOptionType::Ipv6Endpoint:  return IPv6_ENDPOINT_OPTION_PAYLOAD_SIZE;
    }
    return 0U;
}

std::size_t SdOption::encodedSize() const
{
    std::size_t const raw = SD_OPTION_HEADER_SIZE + payloadSize();
    return raw + paddingFor(raw);
}

Status SdMessage::addEntry(SdEntry const& entry)
{
    if (entries_.size() >= MAX_ENTRIES)
    {
        return Status::CapacityExceeded;
    }
    entries_.push_back(entry);
    return Status::Ok;
}

Status SdMessage::addOption(SdOption const& option)
{
    if (options_.size() >= MAX_OPTIONS)
    {
        return Status::CapacityExceeded;
    }
    options_.push_back(option);
    return Status::Ok;
}

Status SdMessage::addEntryWithOptions(
    SdEntry entry,
    etl::span<SdOption const> const options1,
    etl::span<SdOption const> const options2)
{
    if (entries_.size() >= MAX_ENTRIES)
    {
        return Status::CapacityExceeded;
    }
    // The option counts are packed into one byte (4 bits per run).
    if ((options1.size() > 0x0FU) || (options2.size() > 0x0FU))
    {
        return Status::InvalidArgument;
    }
    if ((options_.size() + options1.size() + options2.size()) > MAX_OPTIONS)
    {
        return Status::CapacityExceeded;
    }

    entry.index1   = static_cast<std::uint8_t>(options_.size());
    entry.options1 = static_cast<std::uint8_t>(options1.size());
    for (SdOption const& option : options1)
    {
        options_.push_back(option);
    }

    entry.index2   = static_cast<std::uint8_t>(options_.size());
    entry.options2 = static_cast<std::uint8_t>(options2.size());
    for (SdOption const& option : options2)
    {
        options_.push_back(option);
    }

    entries_.push_back(entry);
    return Status::Ok;
}

std::size_t SdMessage::encodedSize() const
{
    std::size_t size = SD_FLAGS_AND_RESERVED_SIZE + SD_LENGTH_FIELD_SIZE;
    size += entries_.size() * SD_ENTRY_SIZE;
    size += SD_LENGTH_FIELD_SIZE;
    for (SdOption const& option : options_)
    {
        size += option.encodedSize();
    }
    return size;
}

Status SdMessage::encode(
    std::uint8_t* const buffer, std::size_t const bufferSize, std::size_t& written) const
{
    written = 0U;

    if (buffer == nullptr)
    {
        return Status::InvalidArgument;
    }

    for (SdEntry const& entry : entries_)
    {
        if (!isValidEntryType(entry.type))
        {
            return Status::InvalidEntry;
        }
        if (entry.ttl > SD_TTL_MASK)
        {
            return Status::InvalidEntry;
        }
        if ((entry.options1 > 0x0FU) || (entry.options2 > 0x0FU))
        {
            return Status::InvalidEntry;
        }
        if ((static_cast<std::size_t>(entry.index1) + entry.options1) > options_.size())
        {
            return Status::InvalidIndex;
        }
        if ((static_cast<std::size_t>(entry.index2) + entry.options2) > options_.size())
        {
            return Status::InvalidIndex;
        }
    }

    std::size_t const required = encodedSize();
    if (bufferSize < required)
    {
        return Status::BufferTooSmall;
    }

    buffer[0] = flags_;
    buffer[1] = 0U;
    buffer[2] = 0U;
    buffer[3] = 0U;

    std::size_t offset = SD_FLAGS_AND_RESERVED_SIZE;
    detail::writeU32(&buffer[offset], static_cast<std::uint32_t>(entries_.size() * SD_ENTRY_SIZE));
    offset += SD_LENGTH_FIELD_SIZE;

    for (SdEntry const& entry : entries_)
    {
        buffer[offset]      = static_cast<std::uint8_t>(entry.type);
        buffer[offset + 1U] = entry.index1;
        buffer[offset + 2U] = entry.index2;
        buffer[offset + 3U]
            = static_cast<std::uint8_t>((entry.options1 << 4U) | (entry.options2 & 0x0FU));
        detail::writeU16(&buffer[offset + 4U], entry.serviceId);
        detail::writeU16(&buffer[offset + 6U], entry.instanceId);
        buffer[offset + 8U] = entry.majorVersion;
        detail::writeU24(&buffer[offset + 9U], entry.ttl);
        detail::writeU32(&buffer[offset + 12U], entry.minorVersion);
        offset += SD_ENTRY_SIZE;
    }

    std::size_t optionsLength = 0U;
    for (SdOption const& option : options_)
    {
        optionsLength += option.encodedSize();
    }
    detail::writeU32(&buffer[offset], static_cast<std::uint32_t>(optionsLength));
    offset += SD_LENGTH_FIELD_SIZE;

    for (SdOption const& option : options_)
    {
        offset += writeOption(&buffer[offset], option);
    }

    written = offset;
    return Status::Ok;
}

Status SdMessage::decode(std::uint8_t const* const buffer, std::size_t const bufferSize)
{
    if (buffer == nullptr)
    {
        return Status::InvalidArgument;
    }
    // flags + reserved + entries length + options length
    if (bufferSize < (SD_FLAGS_AND_RESERVED_SIZE + (2U * SD_LENGTH_FIELD_SIZE)))
    {
        return Status::BufferTooSmall;
    }

    std::uint8_t const flags          = buffer[0];
    std::uint32_t const entriesLength = detail::readU32(&buffer[4]);
    if ((entriesLength % SD_ENTRY_SIZE) != 0U)
    {
        return Status::InvalidEntry;
    }
    if (static_cast<std::size_t>(entriesLength)
        > (bufferSize - SD_FLAGS_AND_RESERVED_SIZE - SD_LENGTH_FIELD_SIZE - SD_LENGTH_FIELD_SIZE))
    {
        return Status::LengthMismatch;
    }

    std::size_t const entriesOffset   = SD_FLAGS_AND_RESERVED_SIZE + SD_LENGTH_FIELD_SIZE;
    std::size_t const entriesEnd      = entriesOffset + entriesLength;
    std::uint32_t const optionsLength = detail::readU32(&buffer[entriesEnd]);
    if (static_cast<std::size_t>(optionsLength) != (bufferSize - entriesEnd - SD_LENGTH_FIELD_SIZE))
    {
        return Status::LengthMismatch;
    }

    etl::vector<SdEntry, MAX_ENTRIES> entries;
    std::size_t const entryCount = entriesLength / SD_ENTRY_SIZE;
    if (entryCount > MAX_ENTRIES)
    {
        return Status::CapacityExceeded;
    }
    for (std::size_t i = 0U; i < entryCount; ++i)
    {
        std::uint8_t const* const entryBuffer = &buffer[entriesOffset + (i * SD_ENTRY_SIZE)];
        SdEntry entry;
        entry.type = static_cast<SdEntryType>(entryBuffer[0]);
        if (!isValidEntryType(entry.type))
        {
            return Status::InvalidEntry;
        }
        entry.index1       = entryBuffer[1];
        entry.index2       = entryBuffer[2];
        entry.options1     = static_cast<std::uint8_t>(entryBuffer[3] >> 4U);
        entry.options2     = static_cast<std::uint8_t>(entryBuffer[3] & 0x0FU);
        entry.serviceId    = detail::readU16(&entryBuffer[4]);
        entry.instanceId   = detail::readU16(&entryBuffer[6]);
        entry.majorVersion = entryBuffer[8];
        entry.ttl          = detail::readU24(&entryBuffer[9]);
        entry.minorVersion = detail::readU32(&entryBuffer[12]);
        entries.push_back(entry);
    }

    etl::vector<SdOption, MAX_OPTIONS> options;
    std::size_t offset = entriesEnd + SD_LENGTH_FIELD_SIZE;
    while (offset < bufferSize)
    {
        if ((bufferSize - offset) < SD_OPTION_HEADER_SIZE)
        {
            return Status::InvalidOption;
        }

        SdOptionType const type = static_cast<SdOptionType>(buffer[offset]);
        if (!isValidOptionType(type))
        {
            return Status::InvalidOption;
        }
        std::uint16_t const length   = detail::readU16(&buffer[offset + 1U]);
        std::size_t const rawSize    = SD_OPTION_HEADER_SIZE + length;
        std::size_t const paddedSize = rawSize + paddingFor(rawSize);
        if (paddedSize > (bufferSize - offset))
        {
            return Status::InvalidOption;
        }
        if (options.size() >= MAX_OPTIONS)
        {
            return Status::CapacityExceeded;
        }

        std::uint8_t const* const payload = &buffer[offset + SD_OPTION_HEADER_SIZE];
        switch (type)
        {
            case SdOptionType::Configuration:
            {
                if (length < 1U)
                {
                    return Status::InvalidOption;
                }
                std::size_t const textLength = length - 1U;
                if (textLength > SdOption::MAX_CONFIGURATION_LENGTH)
                {
                    return Status::InvalidOption;
                }
                options.push_back(SdOption::fromConfiguration(
                    etl::string_view(reinterpret_cast<char const*>(&payload[1]), textLength)));
                break;
            }
            case SdOptionType::Ipv4Endpoint:
            {
                if (length != IPv4_ENDPOINT_OPTION_PAYLOAD_SIZE)
                {
                    return Status::InvalidOption;
                }
                Ipv4Endpoint endpoint;
                for (std::size_t i = 0U; i < endpoint.address.size(); ++i)
                {
                    endpoint.address[i] = payload[1U + i];
                }
                endpoint.l4Protocol = payload[6];
                endpoint.port       = detail::readU16(&payload[7]);
                options.push_back(SdOption::fromIpv4Endpoint(endpoint));
                break;
            }
            case SdOptionType::Ipv6Endpoint:
            {
                if (length != IPv6_ENDPOINT_OPTION_PAYLOAD_SIZE)
                {
                    return Status::InvalidOption;
                }
                Ipv6Endpoint endpoint;
                for (std::size_t i = 0U; i < endpoint.address.size(); ++i)
                {
                    endpoint.address[i] = payload[1U + i];
                }
                endpoint.l4Protocol = payload[18];
                endpoint.port       = detail::readU16(&payload[19]);
                options.push_back(SdOption::fromIpv6Endpoint(endpoint));
                break;
            }
        }

        offset += paddedSize;
    }

    for (SdEntry const& entry : entries)
    {
        if ((static_cast<std::size_t>(entry.index1) + entry.options1) > options.size())
        {
            return Status::InvalidIndex;
        }
        if ((static_cast<std::size_t>(entry.index2) + entry.options2) > options.size())
        {
            return Status::InvalidIndex;
        }
    }

    flags_   = flags;
    entries_ = entries;
    options_ = options;
    return Status::Ok;
}

void SdMessage::clear()
{
    flags_ = 0U;
    entries_.clear();
    options_.clear();
}

} // namespace someip
