/********************************************************************************
 * Copyright (c) 2026 Accenture
 *
 * This program and the accompanying materials are made available under the
 * terms of the Apache License Version 2.0 which is available at
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * SPDX-License-Identifier: Apache-2.0
 ********************************************************************************/

#include <obd2/FaultManagerDtcProvider.h>
#include <obd2/InMemoryDtcProvider.h>
#include <obd2/InMemoryOdbDataProvider.h>
#include <obd2/Odb2ServiceHandler.h>

#include <cstdint>
#include <initializer_list>
#include <vector>

#include <gtest/gtest.h>

namespace
{

using obd2::DtcList;
using obd2::Result;

DtcList makeDtcs(std::initializer_list<obd2::Dtc> values)
{
    DtcList dtcs{};
    for (auto const value : values)
    {
        dtcs.push_back(value);
    }
    return dtcs;
}

/// DTC provider that only records clear requests.
class CountingDtcProvider : public obd2::IDtcProvider
{
public:
    DtcList getStoredDtcs() const override { return DtcList{}; }

    DtcList getPendingDtcs() const override { return DtcList{}; }

    DtcList getPermanentDtcs() const override { return DtcList{}; }

    void clear() override { ++clearCalls; }

    size_t clearCalls{0U};
};

class Odb2ServiceHandlerTest : public ::testing::Test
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

    obd2::InMemoryOdbDataProvider _dataProvider{};
    obd2::InMemoryDtcProvider _dtcProvider{};
    obd2::Odb2ServiceHandler _handler{_dataProvider, _dtcProvider};
};

TEST_F(Odb2ServiceHandlerTest, SupportedPidBitmap)
{
    // Supported PIDs: 0x04, 0x05, 0x0C, 0x0D, 0x0F, 0x11.
    EXPECT_EQ(
        transact({0x01U, 0x00U}), std::vector<uint8_t>({0x41U, 0x00U, 0x18U, 0x1AU, 0x80U, 0x00U}));
}

TEST_F(Odb2ServiceHandlerTest, CurrentDataEngineLoad)
{
    obd2::LiveData liveData{};
    liveData.engineLoadPercent = 50.0F;
    _dataProvider.setLiveData(liveData);
    EXPECT_EQ(transact({0x01U, 0x04U}), std::vector<uint8_t>({0x41U, 0x04U, 0x80U}));
}

TEST_F(Odb2ServiceHandlerTest, CurrentDataCoolantTemperature)
{
    obd2::LiveData liveData{};
    liveData.coolantTemperatureC = 90;
    _dataProvider.setLiveData(liveData);
    // 90 C + 40 = 130 = 0x82.
    EXPECT_EQ(transact({0x01U, 0x05U}), std::vector<uint8_t>({0x41U, 0x05U, 0x82U}));
}

TEST_F(Odb2ServiceHandlerTest, CurrentDataEngineRpm)
{
    obd2::LiveData liveData{};
    liveData.engineRpm = 3000U;
    _dataProvider.setLiveData(liveData);
    // 3000 rpm * 4 = 12000 = 0x2EE0.
    EXPECT_EQ(transact({0x01U, 0x0CU}), std::vector<uint8_t>({0x41U, 0x0CU, 0x2EU, 0xE0U}));
}

TEST_F(Odb2ServiceHandlerTest, CurrentDataVehicleSpeed)
{
    obd2::LiveData liveData{};
    liveData.vehicleSpeedKmh = 50U;
    _dataProvider.setLiveData(liveData);
    EXPECT_EQ(transact({0x01U, 0x0DU}), std::vector<uint8_t>({0x41U, 0x0DU, 0x32U}));
}

TEST_F(Odb2ServiceHandlerTest, CurrentDataIntakeAirTemperature)
{
    obd2::LiveData liveData{};
    liveData.intakeAirTemperatureC = 25;
    _dataProvider.setLiveData(liveData);
    // 25 C + 40 = 65 = 0x41.
    EXPECT_EQ(transact({0x01U, 0x0FU}), std::vector<uint8_t>({0x41U, 0x0FU, 0x41U}));
}

TEST_F(Odb2ServiceHandlerTest, CurrentDataThrottlePosition)
{
    obd2::LiveData liveData{};
    liveData.throttlePositionPercent = 25.0F;
    _dataProvider.setLiveData(liveData);
    EXPECT_EQ(transact({0x01U, 0x11U}), std::vector<uint8_t>({0x41U, 0x11U, 0x40U}));
}

TEST_F(Odb2ServiceHandlerTest, CurrentDataClampsOutOfRangeValues)
{
    obd2::LiveData liveData{};
    liveData.engineLoadPercent   = 150.0F;
    liveData.coolantTemperatureC = -50;
    liveData.engineRpm           = 20000U;
    _dataProvider.setLiveData(liveData);
    EXPECT_EQ(transact({0x01U, 0x04U}), std::vector<uint8_t>({0x41U, 0x04U, 0xFFU}));
    EXPECT_EQ(transact({0x01U, 0x05U}), std::vector<uint8_t>({0x41U, 0x05U, 0x00U}));
    EXPECT_EQ(transact({0x01U, 0x0CU}), std::vector<uint8_t>({0x41U, 0x0CU, 0xFFU, 0xFFU}));
}

TEST_F(Odb2ServiceHandlerTest, UnsupportedPidIsRejected)
{
    EXPECT_EQ(transact({0x01U, 0x01U}), std::vector<uint8_t>({0x7FU, 0x01U, 0x12U}));
}

TEST_F(Odb2ServiceHandlerTest, FreezeFrameEchoesFrameNumberAndDtc)
{
    _dataProvider.setFreezeFrameDtc(1U, 0x0420U);
    EXPECT_EQ(
        transact({0x02U, 0x02U, 0x01U}), std::vector<uint8_t>({0x42U, 0x02U, 0x01U, 0x04U, 0x20U}));
}

TEST_F(Odb2ServiceHandlerTest, FreezeFrameUnknownFrameIsRejected)
{
    EXPECT_EQ(transact({0x02U, 0x02U, 0x05U}), std::vector<uint8_t>({0x7FU, 0x02U, 0x12U}));
}

TEST_F(Odb2ServiceHandlerTest, StoredDtcs)
{
    _dtcProvider.setStoredDtcs(makeDtcs({0x0100U, 0x0420U}));
    EXPECT_EQ(transact({0x03U}), std::vector<uint8_t>({0x43U, 0x02U, 0x01U, 0x00U, 0x04U, 0x20U}));
}

TEST_F(Odb2ServiceHandlerTest, StoredDtcsEmpty)
{
    EXPECT_EQ(transact({0x03U}), std::vector<uint8_t>({0x43U, 0x00U}));
}

TEST_F(Odb2ServiceHandlerTest, ClearDtcsDelegatesToProvider)
{
    CountingDtcProvider dtcProvider{};
    obd2::Odb2ServiceHandler handler(_dataProvider, dtcProvider);

    uint8_t response[4]     = {};
    uint16_t responseLength = 0U;
    uint8_t const request[] = {0x04U};
    EXPECT_EQ(handler.handle(request, 1U, response, sizeof(response), responseLength), Result::Ok);
    EXPECT_EQ(responseLength, 1U);
    EXPECT_EQ(response[0], 0x44U);
    EXPECT_EQ(dtcProvider.clearCalls, 1U);
}

TEST_F(Odb2ServiceHandlerTest, ClearDtcsKeepsPermanentDtcs)
{
    _dtcProvider.setStoredDtcs(makeDtcs({0x0100U}));
    _dtcProvider.setPendingDtcs(makeDtcs({0x0300U}));
    _dtcProvider.setPermanentDtcs(makeDtcs({0x0A00U}));

    EXPECT_EQ(transact({0x04U}), std::vector<uint8_t>({0x44U}));

    EXPECT_TRUE(_dtcProvider.getStoredDtcs().empty());
    EXPECT_TRUE(_dtcProvider.getPendingDtcs().empty());
    ASSERT_EQ(_dtcProvider.getPermanentDtcs().size(), 1U);
    EXPECT_EQ(_dtcProvider.getPermanentDtcs()[0], 0x0A00U);
}

TEST_F(Odb2ServiceHandlerTest, PendingDtcs)
{
    _dtcProvider.setPendingDtcs(makeDtcs({0x0300U}));
    EXPECT_EQ(transact({0x07U}), std::vector<uint8_t>({0x47U, 0x01U, 0x03U, 0x00U}));
}

TEST_F(Odb2ServiceHandlerTest, PermanentDtcs)
{
    _dtcProvider.setPermanentDtcs(makeDtcs({0x0A00U}));
    EXPECT_EQ(transact({0x0AU}), std::vector<uint8_t>({0x4AU, 0x01U, 0x0AU, 0x00U}));
}

TEST_F(Odb2ServiceHandlerTest, VehicleInfoSupportedPidBitmap)
{
    // Supported mode 0x09 PIDs: 0x02, 0x04.
    EXPECT_EQ(
        transact({0x09U, 0x00U}), std::vector<uint8_t>({0x49U, 0x00U, 0x50U, 0x00U, 0x00U, 0x00U}));
}

TEST_F(Odb2ServiceHandlerTest, VehicleInfoVin)
{
    char const* vin = "1HGCM82633A004352";
    _dataProvider.setVin(vin);

    std::vector<uint8_t> expected{0x49U, 0x02U, 0x01U};
    for (char const* c = vin; *c != '\0'; ++c)
    {
        expected.push_back(static_cast<uint8_t>(*c));
    }
    EXPECT_EQ(transact({0x09U, 0x02U}), expected);
}

TEST_F(Odb2ServiceHandlerTest, VehicleInfoCalibrationId)
{
    _dataProvider.setCalibrationId("CAL-1234");
    EXPECT_EQ(
        transact({0x09U, 0x04U}),
        std::vector<uint8_t>({0x49U, 0x04U, 0x01U, 'C', 'A', 'L', '-', '1', '2', '3', '4'}));
}

TEST_F(Odb2ServiceHandlerTest, VehicleInfoUnsupportedPid)
{
    EXPECT_EQ(transact({0x09U, 0x0AU}), std::vector<uint8_t>({0x7FU, 0x09U, 0x12U}));
}

TEST_F(Odb2ServiceHandlerTest, O2SensorMonitoringStub)
{
    EXPECT_EQ(
        transact({0x05U, 0x00U}), std::vector<uint8_t>({0x45U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U}));
    EXPECT_EQ(transact({0x05U, 0x01U}), std::vector<uint8_t>({0x7FU, 0x05U, 0x12U}));
}

TEST_F(Odb2ServiceHandlerTest, OnBoardMonitoringStub)
{
    EXPECT_EQ(
        transact({0x06U, 0x00U}), std::vector<uint8_t>({0x46U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U}));
    EXPECT_EQ(transact({0x06U, 0x21U}), std::vector<uint8_t>({0x7FU, 0x06U, 0x12U}));
}

TEST_F(Odb2ServiceHandlerTest, ControlOperationStub)
{
    EXPECT_EQ(transact({0x08U, 0x00U}), std::vector<uint8_t>({0x48U, 0x00U}));
    EXPECT_EQ(transact({0x08U, 0x01U}), std::vector<uint8_t>({0x7FU, 0x08U, 0x12U}));
}

TEST_F(Odb2ServiceHandlerTest, UnsupportedService)
{
    EXPECT_EQ(transact({0x0BU}), std::vector<uint8_t>({0x7FU, 0x0BU, 0x11U}));
}

TEST_F(Odb2ServiceHandlerTest, MalformedRequests)
{
    EXPECT_EQ(transact({}), std::vector<uint8_t>({0x7FU, 0x00U, 0x13U}));
    EXPECT_EQ(transact({0x01U}), std::vector<uint8_t>({0x7FU, 0x01U, 0x13U}));
    EXPECT_EQ(transact({0x01U, 0x00U, 0x00U}), std::vector<uint8_t>({0x7FU, 0x01U, 0x13U}));
    EXPECT_EQ(transact({0x02U, 0x02U}), std::vector<uint8_t>({0x7FU, 0x02U, 0x13U}));
    EXPECT_EQ(transact({0x03U, 0x00U}), std::vector<uint8_t>({0x7FU, 0x03U, 0x13U}));
    EXPECT_EQ(transact({0x04U, 0x00U}), std::vector<uint8_t>({0x7FU, 0x04U, 0x13U}));
    EXPECT_EQ(transact({0x09U}), std::vector<uint8_t>({0x7FU, 0x09U, 0x13U}));
}

TEST_F(Odb2ServiceHandlerTest, InsufficientResponseCapacity)
{
    uint8_t response[8]     = {};
    uint16_t responseLength = 0U;

    uint8_t const positiveRequest[] = {0x01U, 0x00U};
    EXPECT_EQ(
        _handler.handle(positiveRequest, 2U, response, 5U, responseLength), Result::BufferTooSmall);
    EXPECT_EQ(responseLength, 0U);

    uint8_t const malformedRequest[] = {0x01U};
    EXPECT_EQ(
        _handler.handle(malformedRequest, 1U, response, 2U, responseLength),
        Result::BufferTooSmall);
    EXPECT_EQ(responseLength, 0U);
}

TEST_F(Odb2ServiceHandlerTest, NullArguments)
{
    uint8_t response[8]     = {};
    uint16_t responseLength = 0U;
    uint8_t const request[] = {0x01U, 0x00U};

    EXPECT_EQ(
        _handler.handle(nullptr, 0U, response, sizeof(response), responseLength),
        Result::InvalidArgument);
    EXPECT_EQ(
        _handler.handle(request, 2U, nullptr, sizeof(response), responseLength),
        Result::InvalidArgument);
}

TEST(Odb2FaultManagerAdapterTest, ConvertsUdsDtcToSaeDtc)
{
    EXPECT_EQ(obd2::FaultManagerDtcProvider::toSaeDtc(0x010000U), 0x0100U);
    EXPECT_EQ(obd2::FaultManagerDtcProvider::toSaeDtc(0x042000U), 0x0420U);
    EXPECT_EQ(obd2::FaultManagerDtcProvider::toSaeDtc(0xC12345U), 0xC123U);
}

TEST(Odb2FaultManagerAdapterTest, MapsStoredAndPendingDtcs)
{
    auto& faultManager                  = faultmanager::FaultManager::instance();
    faultmanager::DtcConfig configs[1U] = {};
    configs[0].dtc                      = 0x010000U;
    ASSERT_TRUE(faultManager.init(configs, 1U));
    faultManager.recordFault(0x010000U);

    obd2::FaultManagerDtcProvider provider(faultManager);

    auto const stored = provider.getStoredDtcs();
    ASSERT_EQ(stored.size(), 1U);
    EXPECT_EQ(stored[0], 0x0100U);

    auto const pending = provider.getPendingDtcs();
    ASSERT_EQ(pending.size(), 1U);
    EXPECT_EQ(pending[0], 0x0100U);

    EXPECT_TRUE(provider.getPermanentDtcs().empty());

    provider.clear();
    EXPECT_TRUE(provider.getStoredDtcs().empty());
    EXPECT_TRUE(provider.getPendingDtcs().empty());
}

} // namespace
