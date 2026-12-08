/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include "dlt/Dlt.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

namespace
{
using namespace ::dlt;

class RecordingSink : public IDltSink
{
public:
    void write(uint8_t const* data, uint16_t length) override
    {
        messages.emplace_back(data, data + length);
    }

    std::vector<std::vector<uint8_t>> messages;
};

class DltTest : public ::testing::Test
{
public:
    DltTest() : fDlt(), fSink()
    {
        fDlt.setSink(&fSink);
        fDlt.setEcuId("OBSW");
        fDlt.setDefaultLogLevel(LogLevel::Info);
    }

protected:
    Dlt fDlt;
    RecordingSink fSink;
};

TEST_F(DltTest, text_message_has_expected_wire_layout)
{
    ASSERT_TRUE(fDlt.registerContext("APP", "CTX"));
    fDlt.setLogLevel("APP", "CTX", LogLevel::Info);

    ASSERT_TRUE(fDlt.log("APP", "CTX", LogLevel::Info, "hi"));
    ASSERT_EQ(1U, fSink.messages.size());

    std::vector<uint8_t> const& message = fSink.messages[0];
    // Standard header: pattern, version, ECU id, session id, timestamp.
    EXPECT_EQ('D', message[0]);
    EXPECT_EQ('L', message[1]);
    EXPECT_EQ('T', message[2]);
    EXPECT_EQ(0x01U, message[3]);
    EXPECT_EQ('O', message[4]);
    EXPECT_EQ('B', message[5]);
    EXPECT_EQ('S', message[6]);
    EXPECT_EQ('W', message[7]);

    // Extended header: verbose log with Info level, one argument, APP/CTX.
    EXPECT_EQ(0x41U, message[16]); // verbose | log type | Info level
    EXPECT_EQ(0x01U, message[17]); // number of arguments
    EXPECT_EQ('A', message[18]);
    EXPECT_EQ('P', message[19]);
    EXPECT_EQ('P', message[20]);
    EXPECT_EQ('\0', message[21]); // ids are null padded to four characters
    EXPECT_EQ('C', message[22]);
    EXPECT_EQ('T', message[23]);
    EXPECT_EQ('X', message[24]);
    EXPECT_EQ('\0', message[25]);

    // Payload: raw argument type info, length and text.
    EXPECT_EQ(0x00U, message[26]);
    EXPECT_EQ(0x00U, message[27]);
    EXPECT_EQ(0x00U, message[28]);
    EXPECT_EQ(0x00U, message[29]);
    EXPECT_EQ(0x00U, message[30]);
    EXPECT_EQ(0x02U, message[31]);
    EXPECT_EQ('h', message[32]);
    EXPECT_EQ('i', message[33]);
    EXPECT_EQ(34U, message.size());
}

TEST_F(DltTest, default_level_filters_verbose_messages)
{
    EXPECT_FALSE(fDlt.log("APP", "CTX", LogLevel::Verbose, "hidden"));
    EXPECT_TRUE(fDlt.log("APP", "CTX", LogLevel::Info, "shown"));
    EXPECT_EQ(1U, fSink.messages.size());
}

TEST_F(DltTest, context_level_enables_debug_messages)
{
    ASSERT_TRUE(fDlt.registerContext("APP", "CTX"));
    EXPECT_FALSE(fDlt.log("APP", "CTX", LogLevel::Debug, "off"));

    fDlt.setLogLevel("APP", "CTX", LogLevel::Debug);
    EXPECT_TRUE(fDlt.log("APP", "CTX", LogLevel::Debug, "on"));
    EXPECT_EQ(1U, fSink.messages.size());
}

TEST_F(DltTest, binary_payload_is_forwarded)
{
    uint8_t const data[] = {0xDEU, 0xADU, 0xBEU, 0xEFU};
    ASSERT_TRUE(fDlt.log("APP", "CTX", LogLevel::Error, data, sizeof(data)));
    ASSERT_EQ(1U, fSink.messages.size());

    std::vector<uint8_t> const& message = fSink.messages[0];
    EXPECT_EQ(0x21U, message[16]); // verbose | log type | Error level
    EXPECT_EQ(0x04U, message[31]); // payload length low byte
    EXPECT_EQ(0xDEU, message[32]);
    EXPECT_EQ(0xEFU, message[35]);
}

TEST_F(DltTest, messages_without_sink_are_counted_as_dropped)
{
    fDlt.setSink(nullptr);
    EXPECT_FALSE(fDlt.log("APP", "CTX", LogLevel::Info, "lost"));
    EXPECT_EQ(1U, fDlt.getDroppedCount());
    EXPECT_EQ(0U, fDlt.getEmittedCount());
}

TEST_F(DltTest, context_table_is_bounded)
{
    for (size_t i = 0U; i < MAX_CONTEXTS; ++i)
    {
        char app[5] = {'A', static_cast<char>('0' + i), 'P', 'P', '\0'};
        EXPECT_TRUE(fDlt.registerContext(app, "CTX"));
    }
    EXPECT_FALSE(fDlt.registerContext("OVR", "FLW"));
}

TEST_F(DltTest, encoding_fails_when_buffer_is_too_small)
{
    uint8_t buffer[8];
    EXPECT_EQ(
        0U,
        fDlt.encode(MessageType::Log, 4U, "APP", "CTX", nullptr, 0U, 0U, buffer, sizeof(buffer)));
}

TEST_F(DltTest, performance_counter_measures_elapsed_time)
{
    PerformanceCounter counter("isr");
    counter.start(100U);
    EXPECT_EQ(0U, counter.lastElapsedMs());
    EXPECT_EQ(50U, counter.stop(150U));
    EXPECT_EQ(50U, counter.lastElapsedMs());
    // Stopping twice keeps the last measurement.
    EXPECT_EQ(50U, counter.stop(200U));
}

} // namespace
