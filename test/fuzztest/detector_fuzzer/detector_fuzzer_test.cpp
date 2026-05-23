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

#define FUZZ_PROJECT_NAME "detector_fuzzer"

#include "battery_stats_service.h"
#include "battery_stats_detector.h"
#include "stats_utils.h"
#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>

using namespace OHOS::PowerMgr;

namespace {
constexpr size_t MIN_DETECTOR_DATA_SIZE = 32;
constexpr size_t INT16_BYTES = sizeof(int16_t);
constexpr size_t INT32_BYTES = sizeof(int32_t);
constexpr size_t INT64_BYTES = sizeof(int64_t);
constexpr size_t MAX_DEVICE_ID_LEN = 32;
constexpr size_t MAX_EVENT_NAME_LEN = 64;
constexpr uint8_t STATS_TYPE_MOD = 32;
constexpr uint8_t STATS_STATE_MOD = 5;
constexpr size_t MIN_STRING_LEN = 1;
constexpr size_t INITIAL_OFFSET = 0;
constexpr int FUZZER_SUCCESS = 0;

void ExtractBasicFields(StatsUtils::StatsData& statsData, const uint8_t* data, size_t size, size_t& offset)
{
    uint8_t statsTypeRaw = data[offset++];
    statsData.type = static_cast<StatsUtils::StatsType>(statsTypeRaw % STATS_TYPE_MOD);
    if (offset < size) {
        statsData.state = static_cast<StatsUtils::StatsState>(data[offset++] % STATS_STATE_MOD);
    }
    if (offset + INT32_BYTES <= size) {
        statsData.uid = *reinterpret_cast<const int32_t*>(&data[offset]);
        offset += INT32_BYTES;
    }
    if (offset + INT32_BYTES <= size) {
        statsData.pid = *reinterpret_cast<const int32_t*>(&data[offset]);
        offset += INT32_BYTES;
    }
}

void ExtractTimeFields(StatsUtils::StatsData& statsData, const uint8_t* data, size_t size, size_t& offset)
{
    if (offset + INT16_BYTES <= size) {
        statsData.level = *reinterpret_cast<const int16_t*>(&data[offset]);
        offset += INT16_BYTES;
    }
    if (offset + INT64_BYTES <= size) {
        statsData.time = *reinterpret_cast<const int64_t*>(&data[offset]);
        offset += INT64_BYTES;
    }
    if (offset + INT64_BYTES <= size) {
        statsData.traffic = *reinterpret_cast<const int64_t*>(&data[offset]);
        offset += INT64_BYTES;
    }
}

void ExtractEventFields(StatsUtils::StatsData& statsData, const uint8_t* data, size_t size, size_t& offset)
{
    if (offset + INT32_BYTES <= size) {
        statsData.eventDataType = *reinterpret_cast<const int32_t*>(&data[offset]);
        offset += INT32_BYTES;
    }
    if (offset + INT32_BYTES <= size) {
        statsData.eventDataExtra = *reinterpret_cast<const int32_t*>(&data[offset]);
        offset += INT32_BYTES;
    }
    if (offset < size) {
        size_t deviceIdLen = data[offset++] % MAX_DEVICE_ID_LEN;
        if (offset + deviceIdLen <= size && deviceIdLen >= MIN_STRING_LEN) {
            statsData.deviceId = std::string(reinterpret_cast<const char*>(&data[offset]), deviceIdLen);
            offset += deviceIdLen;
        }
    }
    if (offset < size) {
        size_t eventNameLen = data[offset++] % MAX_EVENT_NAME_LEN;
        if (offset + eventNameLen <= size && eventNameLen >= MIN_STRING_LEN) {
            statsData.eventDataName = std::string(reinterpret_cast<const char*>(&data[offset]), eventNameLen);
            offset += eventNameLen;
        }
    }
}

StatsUtils::StatsData BuildStatsData(const uint8_t* data, size_t size, size_t& offset)
{
    StatsUtils::StatsData statsData;
    if (offset + INT32_BYTES > size) {
        return statsData;
    }
    ExtractBasicFields(statsData, data, size, offset);
    ExtractTimeFields(statsData, data, size, offset);
    ExtractEventFields(statsData, data, size, offset);
    return statsData;
}

std::vector<StatsUtils::StatsType> GetPredefinedStatsTypes()
{
    return {
        StatsUtils::STATS_TYPE_BLUETOOTH_BR_ON,
        StatsUtils::STATS_TYPE_BLUETOOTH_BR_SCAN,
        StatsUtils::STATS_TYPE_BLUETOOTH_BLE_ON,
        StatsUtils::STATS_TYPE_BLUETOOTH_BLE_SCAN,
        StatsUtils::STATS_TYPE_WIFI_ON,
        StatsUtils::STATS_TYPE_WIFI_SCAN,
        StatsUtils::STATS_TYPE_PHONE_ACTIVE,
        StatsUtils::STATS_TYPE_PHONE_DATA,
        StatsUtils::STATS_TYPE_CAMERA_ON,
        StatsUtils::STATS_TYPE_FLASHLIGHT_ON,
        StatsUtils::STATS_TYPE_GNSS_ON,
        StatsUtils::STATS_TYPE_AUDIO_ON,
        StatsUtils::STATS_TYPE_SCREEN_ON,
        StatsUtils::STATS_TYPE_WAKELOCK_HOLD,
        StatsUtils::STATS_TYPE_ALARM,
        StatsUtils::STATS_TYPE_BATTERY,
        StatsUtils::STATS_TYPE_THERMAL,
        StatsUtils::STATS_TYPE_WORKSCHEDULER,
        StatsUtils::STATS_TYPE_DISTRIBUTEDSCHEDULER
    };
}

class DetectorFuzzer {
public:
    DetectorFuzzer()
    {
        service_ = BatteryStatsService::GetInstance();
        service_->OnStart();
    }

    ~DetectorFuzzer()
    {
        if (service_ != nullptr) {
            service_->OnStop();
        }
    }

    void FuzzDetector(const uint8_t* data, size_t size)
    {
        if (data == nullptr || size < MIN_DETECTOR_DATA_SIZE) {
            return;
        }

        auto detector = service_->GetBatteryStatsDetector();
        if (detector == nullptr) {
            return;
        }

        size_t offset = INITIAL_OFFSET;

        // Test with fuzzed StatsData
        while (offset + MIN_DETECTOR_DATA_SIZE <= size) {
            StatsUtils::StatsData statsData = BuildStatsData(data, size, offset);
            detector->HandleStatsChangedEvent(statsData);
        }

        // Test with predefined StatsTypes
        FuzzPredefinedTypes(detector, data, size);
    }

private:
    void FuzzPredefinedTypes(
        const std::shared_ptr<BatteryStatsDetector>& detector,
        const uint8_t* data,
        size_t size)
    {
        auto types = GetPredefinedStatsTypes();
        size_t offset = INITIAL_OFFSET;

        for (const auto& type : types) {
            StatsUtils::StatsData statsData;
            statsData.type = type;

            if (offset < size) {
                statsData.state = static_cast<StatsUtils::StatsState>(data[offset++] % STATS_STATE_MOD);
            }
            if (offset + INT32_BYTES <= size) {
                statsData.uid = *reinterpret_cast<const int32_t*>(&data[offset]);
                offset += INT32_BYTES;
            }
            if (offset + INT16_BYTES <= size) {
                statsData.level = *reinterpret_cast<const int16_t*>(&data[offset]);
                offset += INT16_BYTES;
            }

            detector->HandleStatsChangedEvent(statsData);
        }
    }

    OHOS::sptr<BatteryStatsService> service_ = nullptr;
};

DetectorFuzzer g_fuzzer;
}

/* Fuzzer entry point */
extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    g_fuzzer.FuzzDetector(data, size);
    return FUZZER_SUCCESS;
}
