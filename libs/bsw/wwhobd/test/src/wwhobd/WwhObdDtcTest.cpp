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

#include <gtest/gtest.h>

namespace
{

TEST(WwhObdDtcTest, EncodesFieldsInJ1939Layout)
{
    wwhobd::WwhObdDtc const dtc{0x12345U, 0x0AU, 0x55U};
    uint8_t bytes[wwhobd::WWH_OBD_DTC_SIZE] = {};

    ASSERT_TRUE(wwhobd::encode(dtc, bytes));
    EXPECT_EQ(bytes[0], 0x24U);
    EXPECT_EQ(bytes[1], 0x68U);
    EXPECT_EQ(bytes[2], 0xAAU);
    EXPECT_EQ(bytes[3], 0xAAU);
}

TEST(WwhObdDtcTest, DecodesFields)
{
    uint8_t const bytes[wwhobd::WWH_OBD_DTC_SIZE] = {0x24U, 0x68U, 0xAAU, 0xAAU};
    wwhobd::WwhObdDtc dtc{};

    ASSERT_TRUE(wwhobd::decode(bytes, dtc));
    EXPECT_EQ(dtc.spn, 0x12345U);
    EXPECT_EQ(dtc.fmi, 0x0AU);
    EXPECT_EQ(dtc.occurrenceCount, 0x55U);
}

TEST(WwhObdDtcTest, EncodeDecodeRoundTrip)
{
    wwhobd::WwhObdDtc const dtcs[] = {
        wwhobd::WwhObdDtc{},
        wwhobd::WwhObdDtc{0x00001U, 0x01U, 0x01U},
        wwhobd::WwhObdDtc{0x12345U, 0x0AU, 0x55U},
        wwhobd::WwhObdDtc{wwhobd::MAX_SPN, wwhobd::MAX_FMI, wwhobd::MAX_OCCURRENCE_COUNT},
    };

    for (auto const& dtc : dtcs)
    {
        uint8_t bytes[wwhobd::WWH_OBD_DTC_SIZE] = {};
        wwhobd::WwhObdDtc decoded{};
        ASSERT_TRUE(wwhobd::encode(dtc, bytes));
        ASSERT_TRUE(wwhobd::decode(bytes, decoded));
        EXPECT_EQ(decoded, dtc);
    }
}

TEST(WwhObdDtcTest, DecodeIgnoresConversionMethodBit)
{
    uint8_t const bytes[wwhobd::WWH_OBD_DTC_SIZE] = {0x00U, 0x00U, 0x00U, 0xFFU};
    wwhobd::WwhObdDtc dtc{};

    ASSERT_TRUE(wwhobd::decode(bytes, dtc));
    EXPECT_EQ(dtc.occurrenceCount, wwhobd::MAX_OCCURRENCE_COUNT);
}

TEST(WwhObdDtcTest, ClampsFieldsToBitWidth)
{
    wwhobd::WwhObdDtc const dtc{0xFFFFFFFFU, 0xFFU, 0xFFU};
    uint8_t bytes[wwhobd::WWH_OBD_DTC_SIZE] = {};
    wwhobd::WwhObdDtc decoded{};

    ASSERT_TRUE(wwhobd::encode(dtc, bytes));
    ASSERT_TRUE(wwhobd::decode(bytes, decoded));
    EXPECT_EQ(decoded.spn, wwhobd::MAX_SPN);
    EXPECT_EQ(decoded.fmi, wwhobd::MAX_FMI);
    EXPECT_EQ(decoded.occurrenceCount, wwhobd::MAX_OCCURRENCE_COUNT);
}

TEST(WwhObdDtcTest, RejectsShortBuffers)
{
    wwhobd::WwhObdDtc const dtc{0x12345U, 0x0AU, 0x55U};
    uint8_t bytes[wwhobd::WWH_OBD_DTC_SIZE - 1U] = {};

    EXPECT_FALSE(wwhobd::encode(dtc, bytes));

    wwhobd::WwhObdDtc decoded{1U, 2U, 3U};
    EXPECT_FALSE(wwhobd::decode(bytes, decoded));
    EXPECT_EQ(decoded.spn, 1U);
    EXPECT_EQ(decoded.fmi, 2U);
    EXPECT_EQ(decoded.occurrenceCount, 3U);
}

TEST(WwhObdDtcTest, ConvertsToLegacyDtc)
{
    wwhobd::WwhObdDtc const dtc{0x12345U, 0x0AU, 0x55U};

    // Legacy 24 bit value = SPN (19 bits) followed by FMI (5 bits).
    EXPECT_EQ(wwhobd::toLegacyDtc(dtc), 0x2468AAU);
}

TEST(WwhObdDtcTest, ConvertsFromLegacyDtc)
{
    wwhobd::WwhObdDtc const dtc = wwhobd::fromLegacyDtc(0x2468AAU);

    EXPECT_EQ(dtc.spn, 0x12345U);
    EXPECT_EQ(dtc.fmi, 0x0AU);
    EXPECT_EQ(dtc.occurrenceCount, 0U);
}

TEST(WwhObdDtcTest, LegacyRoundTripKeepsSpnAndFmi)
{
    wwhobd::WwhObdDtc const dtcs[] = {
        wwhobd::WwhObdDtc{},
        wwhobd::WwhObdDtc{0x00001U, 0x01U, 0x00U},
        wwhobd::WwhObdDtc{0x12345U, 0x0AU, 0x00U},
        wwhobd::WwhObdDtc{wwhobd::MAX_SPN, wwhobd::MAX_FMI, 0x00U},
    };

    for (auto const& dtc : dtcs)
    {
        EXPECT_EQ(wwhobd::fromLegacyDtc(wwhobd::toLegacyDtc(dtc)), dtc);
    }
}

TEST(WwhObdDtcTest, LegacyRoundTripDropsOccurrenceCount)
{
    wwhobd::WwhObdDtc const dtc{0x12345U, 0x0AU, 0x55U};

    EXPECT_EQ(wwhobd::fromLegacyDtc(wwhobd::toLegacyDtc(dtc)).occurrenceCount, 0U);
}

TEST(WwhObdDtcTest, LegacyConversionMasksFields)
{
    wwhobd::WwhObdDtc const dtc = wwhobd::fromLegacyDtc(0xFFFFFFFFU);

    EXPECT_EQ(dtc.spn, wwhobd::MAX_SPN);
    EXPECT_EQ(dtc.fmi, wwhobd::MAX_FMI);
}

TEST(WwhObdDtcTest, EqualityComparesAllFields)
{
    EXPECT_EQ((wwhobd::WwhObdDtc{1U, 2U, 3U}), (wwhobd::WwhObdDtc{1U, 2U, 3U}));
    EXPECT_NE((wwhobd::WwhObdDtc{1U, 2U, 3U}), (wwhobd::WwhObdDtc{2U, 2U, 3U}));
    EXPECT_NE((wwhobd::WwhObdDtc{1U, 2U, 3U}), (wwhobd::WwhObdDtc{1U, 3U, 3U}));
    EXPECT_NE((wwhobd::WwhObdDtc{1U, 2U, 3U}), (wwhobd::WwhObdDtc{1U, 2U, 4U}));
}

} // namespace
