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
#include <wwhobd/InMemoryWwhObdDtcProvider.h>
#include <wwhobd/WwhObdServiceHandler.h>

#include <cstdint>
#include <initializer_list>
#include <vector>

#include <gtest/gtest.h>

namespace
{

using wwhobd::Result;
using wwhobd::WwhObdDtc;
using wwhobd::WwhObdDtcList;

WwhObdDtcList makeDtcs(std::initializer_list<WwhObdDtc> values)
{
    WwhObdDtcList dtcs{};
    for (auto const& value : values)
    {
        dtcs.push_back(value);
    }
    return dtcs;
}

std::vector<uint8_t> makeBytes(std::initializer_list<uint8_t> values)
{
    return std::vector<uint8_t>(values);
}

std::vector<uint8_t> dtcRecord(WwhObdDtc const& dtc, uint8_t trailingByte)
{
    uint8_t encoded[wwhobd::WWH_OBD_DTC_SIZE] = {};
    EXPECT_TRUE(wwhobd::encode(dtc, encoded));
    std::vector<uint8_t> record(encoded, encoded + wwhobd::WWH_OBD_DTC_SIZE);
    record.push_back(trailingByte);
    return record;
}

/// DTC provider that only records clear requests.
class CountingDtcProvider : public wwhobd::IWwhObdDtcProvider
{
public:
    WwhObdDtcList getDtcs() const override { return {}; }

    void clear() override { ++clearCalls; }

    size_t clearCalls{0U};
};

class WwhObdServiceHandlerTest : public ::testing::Test
{
protected:
    std::vector<uint8_t> transact(std::initializer_list<uint8_t> request)
    {
        static uint8_t const emptyRequest = 0U;
        uint8_t const* const requestData = (request.size() == 0U) ? &emptyRequest : request.begin();
        uint8_t response[64]             = {};
        uint16_t responseLength          = 0U;
        Result const result              = _handler.handle(
            requestData,
            static_cast<uint16_t>(request.size()),
            response,
            static_cast<uint16_t>(sizeof(response)),
            responseLength);
        EXPECT_EQ(result, Result::Ok);
        return std::vector<uint8_t>(response, response + responseLength);
    }

    wwhobd::InMemoryWwhObdDataProvider _dataProvider{};
    wwhobd::InMemoryWwhObdDtcProvider _dtcProvider{};
    wwhobd::WwhObdServiceHandler _handler{_dataProvider, _dtcProvider};
};

TEST_F(WwhObdServiceHandlerTest, ReadDataByIdentifierReturnsVin)
{
    char const* const vin = "1HGCM82633A004352";
    _dataProvider.setDidString(wwhobd::DID_VIN, vin);

    std::vector<uint8_t> expected{0x62U, 0xF1U, 0x90U};
    expected.insert(expected.end(), vin, vin + 17);

    EXPECT_EQ(transact({0x22U, 0xF1U, 0x90U}), expected);
}

TEST_F(WwhObdServiceHandlerTest, ReadDataByIdentifierReturnsActiveSession)
{
    _dataProvider.setDidData(wwhobd::DID_ACTIVE_DIAGNOSTIC_SESSION, makeBytes({0x03U}));

    EXPECT_EQ(transact({0x22U, 0xF1U, 0x86U}), makeBytes({0x62U, 0xF1U, 0x86U, 0x03U}));
}

TEST_F(WwhObdServiceHandlerTest, ReadDataByIdentifierReturnsSparePartAndSerialNumber)
{
    _dataProvider.setDidString(wwhobd::DID_SPARE_PART_NUMBER, "SP-1");
    _dataProvider.setDidString(wwhobd::DID_ECU_SERIAL_NUMBER, "SN-2");

    EXPECT_EQ(
        transact({0x22U, 0xF1U, 0x87U}), makeBytes({0x62U, 0xF1U, 0x87U, 'S', 'P', '-', '1'}));
    EXPECT_EQ(
        transact({0x22U, 0xF1U, 0x8CU}), makeBytes({0x62U, 0xF1U, 0x8CU, 'S', 'N', '-', '2'}));
}

TEST_F(WwhObdServiceHandlerTest, ReadDataByIdentifierRejectsUnsupportedDid)
{
    EXPECT_EQ(transact({0x22U, 0x12U, 0x34U}), makeBytes({0x7FU, 0x22U, 0x31U}));
}

TEST_F(WwhObdServiceHandlerTest, ReadDataByIdentifierTreatsEmptyValueAsUnsupported)
{
    _dataProvider.setDidData(wwhobd::DID_VIN, std::vector<uint8_t>{});

    EXPECT_EQ(transact({0x22U, 0xF1U, 0x90U}), makeBytes({0x7FU, 0x22U, 0x31U}));
}

TEST_F(WwhObdServiceHandlerTest, ReadDataByIdentifierRejectsMalformedRequests)
{
    EXPECT_EQ(transact({0x22U}), makeBytes({0x7FU, 0x22U, 0x13U}));
    EXPECT_EQ(transact({0x22U, 0xF1U}), makeBytes({0x7FU, 0x22U, 0x13U}));
    EXPECT_EQ(transact({0x22U, 0xF1U, 0x90U, 0x00U}), makeBytes({0x7FU, 0x22U, 0x13U}));
}

TEST_F(WwhObdServiceHandlerTest, ReadDataByIdentifierRejectsInsufficientCapacity)
{
    _dataProvider.setDidString(wwhobd::DID_VIN, "1HGCM82633A004352");

    uint8_t response[8]     = {};
    uint16_t responseLength = 0U;
    uint8_t const request[] = {0x22U, 0xF1U, 0x90U};
    EXPECT_EQ(_handler.handle(request, 3U, response, 5U, responseLength), Result::BufferTooSmall);
    EXPECT_EQ(responseLength, 0U);
    for (auto const byte : response)
    {
        EXPECT_EQ(byte, 0U);
    }
}

TEST_F(WwhObdServiceHandlerTest, ReportDtcByStatusMask)
{
    _dtcProvider.setDtcs(
        makeDtcs({WwhObdDtc{0x12345U, 0x0AU, 0x01U}, WwhObdDtc{0x00001U, 0x01U, 0x02U}}));

    std::vector<uint8_t> expected{0x59U, 0x02U, 0xFFU};
    for (auto const& record :
         {dtcRecord(WwhObdDtc{0x12345U, 0x0AU, 0x01U}, 0xFFU),
          dtcRecord(WwhObdDtc{0x00001U, 0x01U, 0x02U}, 0xFFU)})
    {
        expected.insert(expected.end(), record.begin(), record.end());
    }

    EXPECT_EQ(transact({0x19U, 0x02U, 0xFFU}), expected);
}

TEST_F(WwhObdServiceHandlerTest, ReportDtcByStatusMaskWithZeroMaskReturnsNoDtcs)
{
    _dtcProvider.setDtcs(makeDtcs({WwhObdDtc{0x12345U, 0x0AU, 0x01U}}));

    EXPECT_EQ(transact({0x19U, 0x02U, 0x00U}), makeBytes({0x59U, 0x02U, 0xFFU}));
}

TEST_F(WwhObdServiceHandlerTest, ReportDtcByStatusMaskRejectsMalformedRequests)
{
    EXPECT_EQ(transact({0x19U}), makeBytes({0x7FU, 0x19U, 0x13U}));
    EXPECT_EQ(transact({0x19U, 0x02U}), makeBytes({0x7FU, 0x19U, 0x13U}));
    EXPECT_EQ(transact({0x19U, 0x02U, 0xFFU, 0x00U}), makeBytes({0x7FU, 0x19U, 0x13U}));
}

TEST_F(WwhObdServiceHandlerTest, ReportSupportedDtc)
{
    _dtcProvider.setDtcs(makeDtcs({WwhObdDtc{0x12345U, 0x0AU, 0x01U}}));

    std::vector<uint8_t> expected{0x59U, 0x0AU, 0xFFU};
    std::vector<uint8_t> const record = dtcRecord(WwhObdDtc{0x12345U, 0x0AU, 0x01U}, 0xFFU);
    expected.insert(expected.end(), record.begin(), record.end());

    EXPECT_EQ(transact({0x19U, 0x0AU}), expected);
}

TEST_F(WwhObdServiceHandlerTest, ReportSnapshotIdentification)
{
    _dtcProvider.setSnapshotSupported(true);
    _dtcProvider.setSnapshotIdentifications(
        {{WwhObdDtc{0x12345U, 0x0AU, 0x01U}, 0x01U}, {WwhObdDtc{0x00001U, 0x01U, 0x02U}, 0x02U}});

    std::vector<uint8_t> expected{0x59U, 0x03U};
    for (auto const& record :
         {dtcRecord(WwhObdDtc{0x12345U, 0x0AU, 0x01U}, 0x01U),
          dtcRecord(WwhObdDtc{0x00001U, 0x01U, 0x02U}, 0x02U)})
    {
        expected.insert(expected.end(), record.begin(), record.end());
    }

    EXPECT_EQ(transact({0x19U, 0x03U}), expected);
}

TEST_F(WwhObdServiceHandlerTest, ReportSnapshotIdentificationUnsupportedByProvider)
{
    EXPECT_EQ(transact({0x19U, 0x03U}), makeBytes({0x7FU, 0x19U, 0x31U}));
}

TEST_F(WwhObdServiceHandlerTest, ReadDtcInformationRejectsUnsupportedSubFunction)
{
    EXPECT_EQ(transact({0x19U, 0x01U}), makeBytes({0x7FU, 0x19U, 0x31U}));
    EXPECT_EQ(transact({0x19U, 0x04U}), makeBytes({0x7FU, 0x19U, 0x31U}));
}

TEST_F(WwhObdServiceHandlerTest, ReadDtcInformationRejectsInsufficientCapacity)
{
    _dtcProvider.setDtcs(
        makeDtcs({WwhObdDtc{0x12345U, 0x0AU, 0x01U}, WwhObdDtc{0x00001U, 0x01U, 0x02U}}));

    uint8_t response[16]    = {};
    uint16_t responseLength = 0U;
    uint8_t const request[] = {0x19U, 0x02U, 0xFFU};
    EXPECT_EQ(_handler.handle(request, 3U, response, 12U, responseLength), Result::BufferTooSmall);
    EXPECT_EQ(responseLength, 0U);

    uint8_t const supportedRequest[] = {0x19U, 0x0AU};
    EXPECT_EQ(
        _handler.handle(supportedRequest, 2U, response, 12U, responseLength),
        Result::BufferTooSmall);
    EXPECT_EQ(responseLength, 0U);
}

TEST_F(WwhObdServiceHandlerTest, ClearDiagnosticInformationDelegatesToProvider)
{
    CountingDtcProvider dtcProvider{};
    wwhobd::WwhObdServiceHandler handler(_dataProvider, dtcProvider);

    uint8_t response[4]     = {};
    uint16_t responseLength = 0U;
    uint8_t const request[] = {0x14U, 0xFFU, 0xFFU, 0xFFU};
    EXPECT_EQ(handler.handle(request, 4U, response, sizeof(response), responseLength), Result::Ok);
    EXPECT_EQ(responseLength, 1U);
    EXPECT_EQ(response[0], 0x54U);
    EXPECT_EQ(dtcProvider.clearCalls, 1U);
}

TEST_F(WwhObdServiceHandlerTest, ClearDiagnosticInformationClearsInMemoryDtcs)
{
    _dtcProvider.setDtcs(makeDtcs({WwhObdDtc{0x12345U, 0x0AU, 0x01U}}));

    EXPECT_EQ(transact({0x14U, 0xFFU, 0xFFU, 0xFFU}), makeBytes({0x54U}));
    EXPECT_TRUE(_dtcProvider.getDtcs().empty());
}

TEST_F(WwhObdServiceHandlerTest, ClearDiagnosticInformationAcceptsEmissionsGroup)
{
    EXPECT_EQ(transact({0x14U, 0x00U, 0xFFU, 0xFFU}), makeBytes({0x54U}));
}

TEST_F(WwhObdServiceHandlerTest, ClearDiagnosticInformationRejectsUnsupportedGroup)
{
    EXPECT_EQ(transact({0x14U, 0x12U, 0x34U, 0x56U}), makeBytes({0x7FU, 0x14U, 0x31U}));
}

TEST_F(WwhObdServiceHandlerTest, ClearDiagnosticInformationRejectsMalformedRequests)
{
    EXPECT_EQ(transact({0x14U}), makeBytes({0x7FU, 0x14U, 0x13U}));
    EXPECT_EQ(transact({0x14U, 0xFFU}), makeBytes({0x7FU, 0x14U, 0x13U}));
    EXPECT_EQ(transact({0x14U, 0xFFU, 0xFFU}), makeBytes({0x7FU, 0x14U, 0x13U}));
    EXPECT_EQ(transact({0x14U, 0xFFU, 0xFFU, 0xFFU, 0x00U}), makeBytes({0x7FU, 0x14U, 0x13U}));
}

TEST_F(WwhObdServiceHandlerTest, ClearDiagnosticInformationRejectsInsufficientCapacity)
{
    CountingDtcProvider dtcProvider{};
    wwhobd::WwhObdServiceHandler handler(_dataProvider, dtcProvider);

    uint8_t response[1]     = {};
    uint16_t responseLength = 0U;
    uint8_t const request[] = {0x14U, 0xFFU, 0xFFU, 0xFFU};
    EXPECT_EQ(handler.handle(request, 4U, response, 0U, responseLength), Result::BufferTooSmall);
    EXPECT_EQ(responseLength, 0U);
    EXPECT_EQ(dtcProvider.clearCalls, 0U);
}

TEST_F(WwhObdServiceHandlerTest, UnsupportedService)
{
    EXPECT_EQ(transact({0x10U}), makeBytes({0x7FU, 0x10U, 0x11U}));
    EXPECT_EQ(transact({0x3EU}), makeBytes({0x7FU, 0x3EU, 0x11U}));
}

TEST_F(WwhObdServiceHandlerTest, EmptyRequest)
{
    EXPECT_EQ(transact({}), makeBytes({0x7FU, 0x00U, 0x13U}));
}

TEST_F(WwhObdServiceHandlerTest, NegativeResponseRejectsInsufficientCapacity)
{
    uint8_t response[2]     = {};
    uint16_t responseLength = 0U;
    uint8_t const request[] = {0x10U};
    EXPECT_EQ(_handler.handle(request, 1U, response, 2U, responseLength), Result::BufferTooSmall);
    EXPECT_EQ(responseLength, 0U);
}

TEST_F(WwhObdServiceHandlerTest, NullArguments)
{
    uint8_t response[8]     = {};
    uint16_t responseLength = 0U;
    uint8_t const request[] = {0x22U, 0xF1U, 0x90U};

    EXPECT_EQ(
        _handler.handle(nullptr, 0U, response, sizeof(response), responseLength),
        Result::InvalidArgument);
    EXPECT_EQ(
        _handler.handle(request, 3U, nullptr, sizeof(response), responseLength),
        Result::InvalidArgument);
}

} // namespace
