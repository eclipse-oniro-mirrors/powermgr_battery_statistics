/*
 * Copyright (c) 2025 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#define FUZZ_PROJECT_NAME "statsinfo_fuzzer"

#include "battery_stats_info.h"
#include "message_parcel.h"
#include <cstdint>
#include <cstddef>
#include <memory>
#include <vector>

using namespace OHOS::PowerMgr;

namespace {
constexpr size_t MIN_INFO_DATA_SIZE = 16;
constexpr size_t INT32_BYTES = sizeof(int32_t);
constexpr size_t DOUBLE_BYTES = sizeof(double);
constexpr uint8_t CONSUMPTION_TYPE_MOD = 18;
constexpr int8_t CONSUMPTION_TYPE_OFFSET = 17;
constexpr int32_t TEST_UID_FIRST = 1000;
constexpr int32_t TEST_UID_SECOND = 1001;
constexpr double TEST_POWER_FIRST = 10.5;
constexpr double TEST_POWER_SECOND = 5.3;
constexpr size_t PARCEL_READ_START = 0;
constexpr size_t INITIAL_OFFSET = 0;
constexpr int FUZZER_SUCCESS = 0;

std::vector<BatteryStatsInfo::ConsumptionType> GetAllConsumptionTypes()
{
    return {
        BatteryStatsInfo::CONSUMPTION_TYPE_INVALID,
        BatteryStatsInfo::CONSUMPTION_TYPE_APP,
        BatteryStatsInfo::CONSUMPTION_TYPE_BLUETOOTH,
        BatteryStatsInfo::CONSUMPTION_TYPE_IDLE,
        BatteryStatsInfo::CONSUMPTION_TYPE_PHONE,
        BatteryStatsInfo::CONSUMPTION_TYPE_RADIO,
        BatteryStatsInfo::CONSUMPTION_TYPE_SCREEN,
        BatteryStatsInfo::CONSUMPTION_TYPE_USER,
        BatteryStatsInfo::CONSUMPTION_TYPE_WIFI,
        BatteryStatsInfo::CONSUMPTION_TYPE_CAMERA,
        BatteryStatsInfo::CONSUMPTION_TYPE_FLASHLIGHT,
        BatteryStatsInfo::CONSUMPTION_TYPE_AUDIO,
        BatteryStatsInfo::CONSUMPTION_TYPE_SENSOR,
        BatteryStatsInfo::CONSUMPTION_TYPE_GNSS,
        BatteryStatsInfo::CONSUMPTION_TYPE_CPU,
        BatteryStatsInfo::CONSUMPTION_TYPE_WAKELOCK,
        BatteryStatsInfo::CONSUMPTION_TYPE_ALARM
    };
}

void TestBatteryStatsInfoSettersGetters(const uint8_t* data, size_t size, size_t& offset)
{
    auto statsInfo = std::make_shared<BatteryStatsInfo>();

    if (offset + INT32_BYTES <= size) {
        int32_t uid = *reinterpret_cast<const int32_t*>(&data[offset]);
        offset += INT32_BYTES;
        statsInfo->SetUid(uid);
        statsInfo->GetUid();
    }

    if (offset + INT32_BYTES <= size) {
        int32_t userId = *reinterpret_cast<const int32_t*>(&data[offset]);
        offset += INT32_BYTES;
        statsInfo->SetUserId(userId);
        statsInfo->GetUserId();
    }

    if (offset < size) {
        uint8_t typeRaw = data[offset++];
        auto type = static_cast<BatteryStatsInfo::ConsumptionType>(
            typeRaw % CONSUMPTION_TYPE_MOD - CONSUMPTION_TYPE_OFFSET);
        statsInfo->SetConsumptioType(type);
        statsInfo->GetConsumptionType();
    }

    if (offset + DOUBLE_BYTES <= size) {
        double power = *reinterpret_cast<const double*>(&data[offset]);
        offset += DOUBLE_BYTES;
        statsInfo->SetPower(power);
        statsInfo->GetPower();
    }
}

void TestBatteryStatsInfoMarshalling(const uint8_t* data, size_t size)
{
    auto statsInfo = std::make_shared<BatteryStatsInfo>();

    size_t offset = INITIAL_OFFSET;
    if (offset + INT32_BYTES <= size) {
        statsInfo->SetUid(*reinterpret_cast<const int32_t*>(&data[offset]));
        offset += INT32_BYTES;
    }
    if (offset + INT32_BYTES <= size) {
        statsInfo->SetUserId(*reinterpret_cast<const int32_t*>(&data[offset]));
        offset += INT32_BYTES;
    }
    if (offset < size) {
        auto type = static_cast<BatteryStatsInfo::ConsumptionType>(
            data[offset++] % CONSUMPTION_TYPE_MOD - CONSUMPTION_TYPE_OFFSET);
        statsInfo->SetConsumptioType(type);
    }
    if (offset + DOUBLE_BYTES <= size) {
        statsInfo->SetPower(*reinterpret_cast<const double*>(&data[offset]));
    }

    // Test Marshalling
    OHOS::MessageParcel parcel;
    statsInfo->Marshalling(parcel);

    // Test Unmarshalling
    parcel.RewindRead(PARCEL_READ_START);
    auto unmarshalledInfo = BatteryStatsInfo::Unmarshalling(parcel);

    // Test with raw fuzz data
    OHOS::MessageParcel fuzzParcel;
    fuzzParcel.WriteBuffer(data, size);
    fuzzParcel.RewindRead(PARCEL_READ_START);
    BatteryStatsInfo::Unmarshalling(fuzzParcel);
}

void TestBatteryStatsInfoReadFromParcel(const uint8_t* data, size_t size)
{
    auto statsInfo = std::make_shared<BatteryStatsInfo>();

    OHOS::MessageParcel parcel;
    parcel.WriteBuffer(data, size);
    parcel.RewindRead(PARCEL_READ_START);
    statsInfo->ReadFromParcel(parcel);
}

void TestConvertConsumptionType()
{
    auto types = GetAllConsumptionTypes();
    for (const auto& type : types) {
        BatteryStatsInfo::ConvertConsumptionType(type);
    }
}

void TestParcelableBatteryStatsList(const uint8_t* data, size_t size)
{
    // Test with fuzz data
    OHOS::MessageParcel fuzzParcel;
    fuzzParcel.WriteBuffer(data, size);
    fuzzParcel.RewindRead(PARCEL_READ_START);
    auto list = ParcelableBatteryStatsList::Unmarshalling(fuzzParcel);
    if (list != nullptr) {
        delete list;
    }

    // Test with valid structure
    ParcelableBatteryStatsList validList;
    auto info1 = std::make_shared<BatteryStatsInfo>();
    info1->SetUid(TEST_UID_FIRST);
    info1->SetConsumptioType(BatteryStatsInfo::CONSUMPTION_TYPE_APP);
    info1->SetPower(TEST_POWER_FIRST);
    validList.statsList_.push_back(info1);

    auto info2 = std::make_shared<BatteryStatsInfo>();
    info2->SetUid(TEST_UID_SECOND);
    info2->SetConsumptioType(BatteryStatsInfo::CONSUMPTION_TYPE_BLUETOOTH);
    info2->SetPower(TEST_POWER_SECOND);
    validList.statsList_.push_back(info2);

    OHOS::MessageParcel validParcel;
    validList.Marshalling(validParcel);

    validParcel.RewindRead(PARCEL_READ_START);
    auto unmarshalledList = ParcelableBatteryStatsList::Unmarshalling(validParcel);
    if (unmarshalledList != nullptr) {
        delete unmarshalledList;
    }
}
}

/* Fuzzer entry point */
extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    if (data == nullptr || size < MIN_INFO_DATA_SIZE) {
        return FUZZER_SUCCESS;
    }

    size_t offset = INITIAL_OFFSET;
    TestBatteryStatsInfoSettersGetters(data, size, offset);
    TestBatteryStatsInfoMarshalling(data, size);
    TestBatteryStatsInfoReadFromParcel(data, size);
    TestConvertConsumptionType();
    TestParcelableBatteryStatsList(data, size);

    return FUZZER_SUCCESS;
}
