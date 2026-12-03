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

#include "statsutils_convert_fuzzer.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "fuzzer/FuzzedDataProvider.h"

#include "stats_utils.h"

using namespace OHOS::PowerMgr;

namespace {
constexpr size_t MAX_NUMBER_TEXT_SIZE = 32;
constexpr uint8_t STATS_TYPE_MOD_BASE = 32;

const std::vector<StatsUtils::StatsType> CONN_TYPES = {
    StatsUtils::STATS_TYPE_BLUETOOTH_BR_ON,
    StatsUtils::STATS_TYPE_BLUETOOTH_BR_SCAN,
    StatsUtils::STATS_TYPE_BLUETOOTH_BLE_ON,
    StatsUtils::STATS_TYPE_BLUETOOTH_BLE_SCAN,
    StatsUtils::STATS_TYPE_WIFI_ON,
    StatsUtils::STATS_TYPE_WIFI_SCAN,
    StatsUtils::STATS_TYPE_PHONE_ACTIVE,
    StatsUtils::STATS_TYPE_PHONE_DATA,
};

const std::vector<StatsUtils::StatsType> COMMON_TYPES = {
    StatsUtils::STATS_TYPE_CAMERA_ON,
    StatsUtils::STATS_TYPE_CAMERA_FLASHLIGHT_ON,
    StatsUtils::STATS_TYPE_FLASHLIGHT_ON,
    StatsUtils::STATS_TYPE_GNSS_ON,
    StatsUtils::STATS_TYPE_SENSOR_GRAVITY_ON,
    StatsUtils::STATS_TYPE_SENSOR_PROXIMITY_ON,
    StatsUtils::STATS_TYPE_AUDIO_ON,
    StatsUtils::STATS_TYPE_SCREEN_ON,
    StatsUtils::STATS_TYPE_SCREEN_BRIGHTNESS,
    StatsUtils::STATS_TYPE_ALARM,
};

const std::vector<StatsUtils::StatsType> CPU_TYPES = {
    StatsUtils::STATS_TYPE_WAKELOCK_HOLD,
    StatsUtils::STATS_TYPE_PHONE_IDLE,
    StatsUtils::STATS_TYPE_CPU_CLUSTER,
    StatsUtils::STATS_TYPE_CPU_SPEED,
    StatsUtils::STATS_TYPE_CPU_ACTIVE,
    StatsUtils::STATS_TYPE_CPU_SUSPEND,
};

const std::vector<StatsUtils::StatsType> DEBUG_TYPES = {
    StatsUtils::STATS_TYPE_BATTERY,
    StatsUtils::STATS_TYPE_WORKSCHEDULER,
    StatsUtils::STATS_TYPE_THERMAL,
    StatsUtils::STATS_TYPE_DISTRIBUTEDSCHEDULER,
};

void ConsumeResult(const std::string& value)
{
    volatile size_t length = value.length();
    (void)length;
}

void FuzzConvertStatsType(StatsUtils::StatsType type)
{
    ConsumeResult(StatsUtils::ConvertStatsType(type));
}

void ExerciseAllKnownTypesOnce()
{
    for (auto type : CONN_TYPES) {
        FuzzConvertStatsType(type);
    }
    for (auto type : COMMON_TYPES) {
        FuzzConvertStatsType(type);
    }
    for (auto type : CPU_TYPES) {
        FuzzConvertStatsType(type);
    }
    for (auto type : DEBUG_TYPES) {
        FuzzConvertStatsType(type);
    }
    FuzzConvertStatsType(StatsUtils::STATS_TYPE_INVALID);
}
} // namespace

extern "C" int LLVMFuzzerInitialize(int* argc, char*** argv)
{
    (void)argc;
    (void)argv;
    ExerciseAllKnownTypesOnce();
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    FuzzedDataProvider provider(data, size);
    uint8_t rawType = provider.ConsumeIntegral<uint8_t>();
    auto fuzzType = static_cast<StatsUtils::StatsType>(rawType % STATS_TYPE_MOD_BASE);
    FuzzConvertStatsType(fuzzType);

    std::string numberText = provider.ConsumeRandomLengthString(MAX_NUMBER_TEXT_SIZE);
    int64_t parsedResult = 0;
    (void)StatsUtils::ParseStrtollResult(numberText, parsedResult);
    return 0;
}
