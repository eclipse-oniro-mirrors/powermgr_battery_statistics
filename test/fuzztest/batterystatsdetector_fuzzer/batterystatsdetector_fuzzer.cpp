/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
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

#include "batterystatsdetector_fuzzer.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "fuzzer/FuzzedDataProvider.h"

#include "battery_stats_detector.h"
#include "battery_stats_service.h"
#include "stats_helper.h"

using namespace OHOS::PowerMgr;

namespace {
constexpr size_t MAX_FUZZ_STRING_SIZE = 64;
constexpr int16_t MIN_LEVEL = 0;
constexpr int16_t MAX_LEVEL = 255;
constexpr int64_t MIN_STATS_VALUE = 0;
constexpr int64_t MAX_STATS_VALUE = 1000000;
constexpr int32_t MIN_UID = 0;
constexpr uint8_t MIN_DETECTOR_CALLS = 1;
constexpr uint8_t MAX_DETECTOR_CALLS = 8;
constexpr int32_t FIXED_UID = 1000;
constexpr int32_t FIXED_PID = 2000;
constexpr int16_t FIXED_LEVEL = 100;

const std::vector<StatsUtils::StatsType> ALL_DETECTOR_TYPES = {
    StatsUtils::STATS_TYPE_INVALID,
    StatsUtils::STATS_TYPE_WIFI_SCAN,
    StatsUtils::STATS_TYPE_ALARM,
    StatsUtils::STATS_TYPE_SENSOR_GRAVITY_ON,
    StatsUtils::STATS_TYPE_SENSOR_PROXIMITY_ON,
    StatsUtils::STATS_TYPE_SCREEN_ON,
    StatsUtils::STATS_TYPE_SCREEN_BRIGHTNESS,
    StatsUtils::STATS_TYPE_BLUETOOTH_BR_ON,
    StatsUtils::STATS_TYPE_BLUETOOTH_BR_SCAN,
    StatsUtils::STATS_TYPE_BLUETOOTH_BLE_ON,
    StatsUtils::STATS_TYPE_BLUETOOTH_BLE_SCAN,
    StatsUtils::STATS_TYPE_WIFI_ON,
    StatsUtils::STATS_TYPE_PHONE_ACTIVE,
    StatsUtils::STATS_TYPE_PHONE_DATA,
    StatsUtils::STATS_TYPE_CAMERA_ON,
    StatsUtils::STATS_TYPE_CAMERA_FLASHLIGHT_ON,
    StatsUtils::STATS_TYPE_FLASHLIGHT_ON,
    StatsUtils::STATS_TYPE_GNSS_ON,
    StatsUtils::STATS_TYPE_AUDIO_ON,
    StatsUtils::STATS_TYPE_WAKELOCK_HOLD,
    StatsUtils::STATS_TYPE_DISPLAY,
    StatsUtils::STATS_TYPE_BATTERY,
    StatsUtils::STATS_TYPE_WORKSCHEDULER,
    StatsUtils::STATS_TYPE_THERMAL,
    StatsUtils::STATS_TYPE_DISTRIBUTEDSCHEDULER,
};

const std::vector<StatsUtils::StatsState> STATE_SEEDS = {
    StatsUtils::STATS_STATE_INVALID,
    StatsUtils::STATS_STATE_ACTIVATED,
    StatsUtils::STATS_STATE_DEACTIVATED,
    StatsUtils::STATS_STATE_WORKSCHEDULER_SCHEDULED,
    StatsUtils::STATS_STATE_WORKSCHEDULER_EXECUTED,
};

StatsUtils::StatsData BuildStatsData(
    FuzzedDataProvider& provider, StatsUtils::StatsType type, StatsUtils::StatsState state)
{
    StatsUtils::StatsData statsData;
    statsData.type = type;
    statsData.state = state;
    statsData.uid = std::max(provider.ConsumeIntegral<int32_t>(), MIN_UID);
    statsData.pid = provider.ConsumeIntegral<int32_t>();
    statsData.eventDataName = "name_" + provider.ConsumeRandomLengthString(MAX_FUZZ_STRING_SIZE);
    statsData.eventDebugInfo = "debug_" + provider.ConsumeRandomLengthString(MAX_FUZZ_STRING_SIZE);
    int16_t level = provider.ConsumeIntegralInRange<int16_t>(MIN_LEVEL, MAX_LEVEL);
    statsData.eventDataType = static_cast<int32_t>(state);
    statsData.eventDataExtra = static_cast<int32_t>(level);
    statsData.level = level;
    statsData.time = provider.ConsumeIntegralInRange<int64_t>(MIN_STATS_VALUE, MAX_STATS_VALUE);
    statsData.traffic = provider.ConsumeIntegralInRange<int64_t>(MIN_STATS_VALUE, MAX_STATS_VALUE);
    statsData.deviceId = "device_" + provider.ConsumeRandomLengthString(MAX_FUZZ_STRING_SIZE);
    return statsData;
}

class BatteryStatsDetectorFuzzer {
public:
    void Initialize()
    {
        service_ = BatteryStatsService::GetInstance();
        if (service_ != nullptr) {
            service_->OnStart();
        }
        StatsHelper::SetOnBattery(true);
        DispatchFixedBranches();
    }

    void Fuzz(FuzzedDataProvider& provider)
    {
        uint8_t callCount = provider.ConsumeIntegralInRange<uint8_t>(MIN_DETECTOR_CALLS, MAX_DETECTOR_CALLS);
        for (uint8_t index = 0; index < callCount; ++index) {
            StatsUtils::StatsType type
                = ALL_DETECTOR_TYPES[provider.ConsumeIntegral<uint8_t>() % ALL_DETECTOR_TYPES.size()];
            StatsUtils::StatsState state = STATE_SEEDS[provider.ConsumeIntegral<uint8_t>() % STATE_SEEDS.size()];
            detector_.HandleStatsChangedEvent(BuildStatsData(provider, type, state));
        }
    }

private:
    void DispatchFixedBranches()
    {
        StatsUtils::StatsData fixedData;
        fixedData.uid = FIXED_UID;
        fixedData.pid = FIXED_PID;
        fixedData.level = FIXED_LEVEL;
        fixedData.eventDataExtra = FIXED_LEVEL;
        fixedData.eventDataName = "fixed_name";
        fixedData.eventDebugInfo = "fixed_debug";
        fixedData.deviceId = "fixed_device";
        fixedData.type = StatsUtils::STATS_TYPE_SCREEN_ON;
        fixedData.state = StatsUtils::STATS_STATE_ACTIVATED;
        detector_.HandleStatsChangedEvent(fixedData);
        fixedData.type = StatsUtils::STATS_TYPE_SCREEN_BRIGHTNESS;
        detector_.HandleStatsChangedEvent(fixedData);
        fixedData.type = StatsUtils::STATS_TYPE_CAMERA_ON;
        detector_.HandleStatsChangedEvent(fixedData);
        fixedData.type = StatsUtils::STATS_TYPE_CAMERA_FLASHLIGHT_ON;
        detector_.HandleStatsChangedEvent(fixedData);
        fixedData.type = StatsUtils::STATS_TYPE_CAMERA_ON;
        fixedData.state = StatsUtils::STATS_STATE_DEACTIVATED;
        detector_.HandleStatsChangedEvent(fixedData);
    }

    OHOS::sptr<BatteryStatsService> service_ = nullptr;
    BatteryStatsDetector detector_;
};

BatteryStatsDetectorFuzzer* g_detectorFuzzer = nullptr;
} // namespace

extern "C" int LLVMFuzzerInitialize(int* argc, char*** argv)
{
    (void)argc;
    (void)argv;
    static BatteryStatsDetectorFuzzer fuzzer;
    g_detectorFuzzer = &fuzzer;
    fuzzer.Initialize();
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    FuzzedDataProvider provider(data, size);
    g_detectorFuzzer->Fuzz(provider);
    return 0;
}
