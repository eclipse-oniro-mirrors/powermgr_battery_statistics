/*
 * Copyright (c) 2021 Huawei Device Co., Ltd.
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
#include <cstring>
#include <vector>

#define private public
#include "stats_utils.h"
#undef private

using namespace OHOS::PowerMgr;

namespace {
constexpr size_t MIN_FUZZ_SIZE = 1;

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

template<typename T>
T ReadValue(const uint8_t* data, size_t size, size_t& offset, T defaultValue)
{
    if (data == nullptr || offset + sizeof(T) > size) {
        return defaultValue;
    }
    T value;
    std::memcpy(&value, data + offset, sizeof(T));
    offset += sizeof(T);
    return value;
}

void ConsumeResult(const std::string& value)
{
    volatile size_t length = value.length();
    (void)length;
}

void FuzzConvertStatsType(StatsUtils::StatsType type)
{
    ConsumeResult(StatsUtils::ConvertStatsType(type));
}

void FuzzAllKnownTypes()
{
    for (auto type : CONN_TYPES) {
        ConsumeResult(StatsUtils::ConvertTypeForConn(type));
        FuzzConvertStatsType(type);
    }
    for (auto type : COMMON_TYPES) {
        ConsumeResult(StatsUtils::ConvertTypeForCommon(type));
        FuzzConvertStatsType(type);
    }
    for (auto type : CPU_TYPES) {
        ConsumeResult(StatsUtils::ConvertTypeForCpu(type));
        FuzzConvertStatsType(type);
    }
    for (auto type : DEBUG_TYPES) {
        ConsumeResult(StatsUtils::ConvertTypeForDebug(type));
        FuzzConvertStatsType(type);
    }
}

void FuzzDefaultBranches(StatsUtils::StatsType type)
{
    ConsumeResult(StatsUtils::ConvertTypeForConn(type));
    ConsumeResult(StatsUtils::ConvertTypeForCommon(type));
    ConsumeResult(StatsUtils::ConvertTypeForCpu(type));
    ConsumeResult(StatsUtils::ConvertTypeForDebug(type));
    FuzzConvertStatsType(type);
    FuzzConvertStatsType(StatsUtils::STATS_TYPE_INVALID);
}
} // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    if (data == nullptr || size < MIN_FUZZ_SIZE) {
        return 0;
    }

    size_t offset = 0;
    int32_t rawType = ReadValue<int32_t>(data, size, offset, static_cast<int32_t>(StatsUtils::STATS_TYPE_INVALID));
    auto fuzzType = static_cast<StatsUtils::StatsType>(rawType);

    FuzzAllKnownTypes();
    FuzzDefaultBranches(fuzzType);
    return 0;
}

