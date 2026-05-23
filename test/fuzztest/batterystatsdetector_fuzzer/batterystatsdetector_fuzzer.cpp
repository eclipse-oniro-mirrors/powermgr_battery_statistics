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

#include "batterystatsdetector_fuzzer.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#define private public
#include "battery_stats_detector.h"
#undef private

#include "battery_stats_service.h"
#include "stats_helper.h"

using namespace OHOS::PowerMgr;

namespace {
constexpr size_t MIN_FUZZ_SIZE = 1;
constexpr size_t MAX_FUZZ_STRING_SIZE = 64;
constexpr int32_t DEFAULT_UID = 1000;
constexpr int32_t DEFAULT_PID = 2000;
constexpr int16_t MAX_LEVEL = 255;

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

std::string MakeFuzzString(const uint8_t* data, size_t size, size_t offset)
{
    if (data == nullptr || offset >= size) {
        return "detector_fuzz";
    }
    size_t copyLen = std::min(MAX_FUZZ_STRING_SIZE, size - offset);
    std::string value(reinterpret_cast<const char*>(data + offset), copyLen);
    value.erase(std::remove(value.begin(), value.end(), '\0'), value.end());
    return value.empty() ? "detector_fuzz" : value;
}

StatsUtils::StatsData BuildStatsData(StatsUtils::StatsType type, StatsUtils::StatsState state, int16_t level,
    int32_t uid, int32_t pid, int64_t time, int64_t traffic, const std::string& text)
{
    StatsUtils::StatsData statsData;
    statsData.type = type;
    statsData.state = state;
    statsData.uid = uid;
    statsData.pid = pid;
    statsData.eventDataName = "name_" + text;
    statsData.eventDebugInfo = "debug_" + text;
    statsData.eventDataType = static_cast<int32_t>(state);
    statsData.eventDataExtra = static_cast<int32_t>(level);
    statsData.level = level;
    statsData.time = time;
    statsData.traffic = traffic;
    statsData.deviceId = "device_" + text;
    return statsData;
}

int16_t NormalizeLevel(int16_t level)
{
    if (level < 0) {
        return 0;
    }
    return static_cast<int16_t>(level % (MAX_LEVEL + 1));
}

class BatteryStatsDetectorFuzzer {
public:
    BatteryStatsDetectorFuzzer()
    {
        service_ = BatteryStatsService::GetInstance();
        if (service_ != nullptr) {
            service_->OnStart();
            StatsHelper::SetOnBattery(true);
        }
    }

    ~BatteryStatsDetectorFuzzer()
    {
        if (service_ != nullptr) {
            service_->OnStop();
        }
    }

    void Fuzz(const uint8_t* data, size_t size)
    {
        if (data == nullptr || size < MIN_FUZZ_SIZE) {
            return;
        }

        size_t offset = 0;
        uint8_t typeIndex = ReadValue<uint8_t>(data, size, offset, 0);
        uint8_t stateIndex = ReadValue<uint8_t>(data, size, offset, 1);
        int16_t level = NormalizeLevel(ReadValue<int16_t>(data, size, offset, 1));
        int32_t uid = std::max(ReadValue<int32_t>(data, size, offset, DEFAULT_UID), 0);
        int32_t pid = ReadValue<int32_t>(data, size, offset, DEFAULT_PID);
        int64_t time = std::max<int64_t>(ReadValue<int64_t>(data, size, offset, 1), 0);
        int64_t traffic = std::max<int64_t>(ReadValue<int64_t>(data, size, offset, 1), 0);
        std::string text = MakeFuzzString(data, size, offset);

        auto selectedType = ALL_DETECTOR_TYPES[typeIndex % ALL_DETECTOR_TYPES.size()];
        auto selectedState = STATE_SEEDS[stateIndex % STATE_SEEDS.size()];
        FuzzSelectedData(selectedType, selectedState, level, uid, pid, time, traffic, text);
        FuzzAllBranches(level, uid, pid, time, traffic, text);
        FuzzDirectDebugHandlers(level, uid, pid, time, traffic, text);
    }

private:
    void FuzzSelectedData(StatsUtils::StatsType type, StatsUtils::StatsState state, int16_t level,
        int32_t uid, int32_t pid, int64_t time, int64_t traffic, const std::string& text)
    {
        auto statsData = BuildStatsData(type, state, level, uid, pid, time, traffic, text);
        detector_.IsDurationRelated(type);
        detector_.IsStateRelated(type);
        detector_.HandleStatsChangedEvent(statsData);
        detector_.HandleDebugInfo(statsData);
    }

    void FuzzAllBranches(int16_t level, int32_t uid, int32_t pid, int64_t time, int64_t traffic,
        const std::string& text)
    {
        for (auto type : ALL_DETECTOR_TYPES) {
            detector_.IsDurationRelated(type);
            detector_.IsStateRelated(type);
            for (auto state : STATE_SEEDS) {
                auto statsData = BuildStatsData(type, state, level, uid, pid, time, traffic, text);
                detector_.HandleStatsChangedEvent(statsData);
            }
        }

        auto screenOn = BuildStatsData(StatsUtils::STATS_TYPE_SCREEN_ON, StatsUtils::STATS_STATE_ACTIVATED,
            level, uid, pid, time, traffic, text);
        detector_.HandleStatsChangedEvent(screenOn);
        auto brightness = BuildStatsData(StatsUtils::STATS_TYPE_SCREEN_BRIGHTNESS, StatsUtils::STATS_STATE_ACTIVATED,
            level, uid, pid, time, traffic, text);
        detector_.HandleStatsChangedEvent(brightness);

        auto cameraOn = BuildStatsData(StatsUtils::STATS_TYPE_CAMERA_ON, StatsUtils::STATS_STATE_ACTIVATED,
            level, uid, pid, time, traffic, text);
        detector_.HandleStatsChangedEvent(cameraOn);
        auto cameraFlash = BuildStatsData(StatsUtils::STATS_TYPE_CAMERA_FLASHLIGHT_ON,
            StatsUtils::STATS_STATE_ACTIVATED, level, uid, pid, time, traffic, text);
        detector_.HandleStatsChangedEvent(cameraFlash);
        auto cameraOff = BuildStatsData(StatsUtils::STATS_TYPE_CAMERA_ON, StatsUtils::STATS_STATE_DEACTIVATED,
            level, uid, pid, time, traffic, text);
        detector_.HandleStatsChangedEvent(cameraOff);
    }

    void FuzzDirectDebugHandlers(int16_t level, int32_t uid, int32_t pid, int64_t time, int64_t traffic,
        const std::string& text)
    {
        int64_t bootTimeMs = StatsHelper::GetBootTimeMs();
        std::string debugInfo;

        detector_.HandleThermalInfo(BuildStatsData(StatsUtils::STATS_TYPE_THERMAL, StatsUtils::STATS_STATE_INVALID,
            level, uid, pid, time, traffic, text), bootTimeMs, debugInfo);
        detector_.HandleBatteryInfo(BuildStatsData(StatsUtils::STATS_TYPE_BATTERY, StatsUtils::STATS_STATE_INVALID,
            level, uid, pid, time, traffic, text), bootTimeMs, debugInfo);
        detector_.HandleDisplayInfo(BuildStatsData(StatsUtils::STATS_TYPE_DISPLAY, StatsUtils::STATS_STATE_INVALID,
            level, uid, pid, time, traffic, text), bootTimeMs, debugInfo);
        detector_.HandleWakelockInfo(BuildStatsData(StatsUtils::STATS_TYPE_WAKELOCK_HOLD,
            StatsUtils::STATS_STATE_ACTIVATED, level, uid, pid, time, traffic, text), bootTimeMs, debugInfo);
        detector_.HandleWorkschedulerInfo(BuildStatsData(StatsUtils::STATS_TYPE_WORKSCHEDULER,
            StatsUtils::STATS_STATE_WORKSCHEDULER_SCHEDULED, level, uid, pid, time, traffic, text),
            bootTimeMs, debugInfo);
        detector_.HandlePhoneInfo(BuildStatsData(StatsUtils::STATS_TYPE_PHONE_ACTIVE,
            StatsUtils::STATS_STATE_ACTIVATED, level, uid, pid, time, traffic, text), bootTimeMs, debugInfo);
        detector_.HandleFlashlightInfo(BuildStatsData(StatsUtils::STATS_TYPE_FLASHLIGHT_ON,
            StatsUtils::STATS_STATE_ACTIVATED, level, uid, pid, time, traffic, text), bootTimeMs, debugInfo);
        detector_.HandleFlashlightInfo(BuildStatsData(StatsUtils::STATS_TYPE_FLASHLIGHT_ON,
            StatsUtils::STATS_STATE_DEACTIVATED, level, uid, pid, time, traffic, text), bootTimeMs, debugInfo);
        detector_.HandleDistributedSchedulerInfo(BuildStatsData(StatsUtils::STATS_TYPE_DISTRIBUTEDSCHEDULER,
            StatsUtils::STATS_STATE_INVALID, level, uid, pid, time, traffic, text), bootTimeMs, debugInfo);
    }

    OHOS::sptr<BatteryStatsService> service_ = nullptr;
    BatteryStatsDetector detector_;
};

BatteryStatsDetectorFuzzer g_fuzzer;
} // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    g_fuzzer.Fuzz(data, size);
    return 0;
}

