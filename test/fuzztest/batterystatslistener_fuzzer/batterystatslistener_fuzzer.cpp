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

#include "batterystatslistener_fuzzer.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "battery_stats_listener.h"
#include "battery_stats_service.h"
#include "hisysevent_record.h"
#include "stats_helper.h"
#include "stats_hisysevent.h"
#include "stats_types.h"

using namespace OHOS::HiviewDFX;
using namespace OHOS::PowerMgr;

namespace {
constexpr size_t MIN_FUZZ_SIZE = 1;
constexpr size_t MAX_FUZZ_STRING_SIZE = 64;
constexpr int32_t DEFAULT_UID = 1000;
constexpr int32_t DEFAULT_PID = 2000;
constexpr int32_t DEFAULT_EVENT_TYPE = 1;

const std::vector<std::string> EVENT_NAMES = {
    StatsHiSysEvent::POWER_RUNNINGLOCK,
    StatsHiSysEvent::SCREEN_STATE,
    StatsHiSysEvent::BRIGHTNESS_NIT,
    StatsHiSysEvent::BACKLIGHT_DISCOUNT,
    StatsHiSysEvent::AMBIENT_LIGHT,
    StatsHiSysEvent::BATTERY_CHANGED,
    StatsHiSysEvent::POWER_TEMPERATURE,
    StatsHiSysEvent::THERMAL_LEVEL_CHANGED,
    StatsHiSysEvent::POWER_WORKSCHEDULER,
    StatsHiSysEvent::WORK_ADD,
    StatsHiSysEvent::WORK_REMOVE,
    StatsHiSysEvent::WORK_START,
    StatsHiSysEvent::WORK_STOP,
    StatsHiSysEvent::TORCH_STATE,
    StatsHiSysEvent::CAMERA_CONNECT,
    StatsHiSysEvent::CAMERA_DISCONNECT,
    StatsHiSysEvent::FLASHLIGHT_ON,
    StatsHiSysEvent::FLASHLIGHT_OFF,
    StatsHiSysEvent::STREAM_CHANGE,
    StatsHiSysEvent::POWER_SENSOR_GRAVITY,
    StatsHiSysEvent::POWER_SENSOR_PROXIMITY,
    StatsHiSysEvent::GNSS_STATE,
    StatsHiSysEvent::BR_SWITCH_STATE,
    StatsHiSysEvent::DISCOVERY_STATE,
    StatsHiSysEvent::BLE_SWITCH_STATE,
    StatsHiSysEvent::BLE_SCAN_START,
    StatsHiSysEvent::BLE_SCAN_STOP,
    StatsHiSysEvent::WIFI_CONNECTION,
    StatsHiSysEvent::WIFI_SCAN,
    StatsHiSysEvent::WIFI_SIGNAL,
    StatsHiSysEvent::WIFI_BAND,
    StatsHiSysEvent::START_REMOTE_ABILITY,
    StatsHiSysEvent::MISC_TIME_STATISTIC_REPORT,
    StatsHiSysEvent::THERMAL_ACTION_TRIGGERED,
    StatsHiSysEvent::CALL_STATE,
    StatsHiSysEvent::DATA_CONNECTION_STATE,
};

const std::vector<std::string> NUMERIC_STATE_EVENTS = {
    StatsHiSysEvent::POWER_RUNNINGLOCK,
    StatsHiSysEvent::SCREEN_STATE,
    StatsHiSysEvent::TORCH_STATE,
    StatsHiSysEvent::STREAM_CHANGE,
    StatsHiSysEvent::POWER_SENSOR_GRAVITY,
    StatsHiSysEvent::POWER_SENSOR_PROXIMITY,
    StatsHiSysEvent::BR_SWITCH_STATE,
    StatsHiSysEvent::DISCOVERY_STATE,
    StatsHiSysEvent::BLE_SWITCH_STATE,
    StatsHiSysEvent::WIFI_CONNECTION,
    StatsHiSysEvent::CALL_STATE,
    StatsHiSysEvent::DATA_CONNECTION_STATE,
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

std::string EscapeJsonString(const std::string& value)
{
    std::string escaped;
    escaped.reserve(value.size());
    for (char ch : value) {
        switch (ch) {
            case '\\':
                escaped.append("\\\\");
                break;
            case '"':
                escaped.append("\\\"");
                break;
            case '\b':
                escaped.append("\\b");
                break;
            case '\f':
                escaped.append("\\f");
                break;
            case '\n':
                escaped.append("\\n");
                break;
            case '\r':
                escaped.append("\\r");
                break;
            case '\t':
                escaped.append("\\t");
                break;
            default:
                if (static_cast<unsigned char>(ch) >= 0x20) {
                    escaped.push_back(ch);
                }
                break;
        }
    }
    return escaped;
}

std::string MakeFuzzString(const uint8_t* data, size_t size, size_t offset)
{
    if (data == nullptr || offset >= size) {
        return "fuzz_value";
    }
    size_t copyLen = std::min(MAX_FUZZ_STRING_SIZE, size - offset);
    return EscapeJsonString(std::string(reinterpret_cast<const char*>(data + offset), copyLen));
}

std::string BuildEventJson(const std::string& eventName, int32_t state, int16_t level, int32_t uid, int32_t pid,
    const std::string& fuzzText, bool useStringState = false, const std::string& stringState = "")
{
    int64_t safeState = state;
    int64_t safeUid = uid;
    std::ostringstream json;
    json << "{";
    json << "\"domain_\":\"PowerStats\",";
    json << "\"name_\":\"" << eventName << "\",";
    json << "\"type_\":" << DEFAULT_EVENT_TYPE << ",";
    json << "\"UID\":" << uid << ",";
    json << "\"PID\":" << pid << ",";
    if (useStringState) {
        json << "\"STATE\":\"" << stringState << "\",";
    } else {
        json << "\"STATE\":" << state << ",";
    }
    json << "\"ID\":\"device_" << fuzzText << "\",";
    json << "\"TYPE\":" << ((safeState % 8 + 8) % 8) << ",";
    json << "\"NAME\":\"name_" << fuzzText << "\",";
    json << "\"LOG_LEVEL\":" << ((safeState % 5 + 5) % 5) << ",";
    json << "\"TAG\":\"tag_" << fuzzText << "\",";
    json << "\"MESSAGE\":\"message_" << fuzzText << "\",";
    json << "\"BRIGHTNESS\":" << level << ",";
    json << "\"REASON\":\"reason_" << fuzzText << "\",";
    json << "\"NIT\":" << (level + 1) << ",";
    json << "\"RATIO\":" << (static_cast<double>((safeState % 100 + 100) % 100) / 10.0) << ",";
    json << "\"LEVEL\":" << level << ",";
    json << "\"CHARGER\":" << state << ",";
    json << "\"VOLTAGE\":" << (safeState * 10 + 1) << ",";
    json << "\"HEALTH\":" << (safeState + 2) << ",";
    json << "\"TEMPERATURE\":" << (safeState * 3 + 20) << ",";
    json << "\"ACTION\":\"action_" << fuzzText << "\",";
    json << "\"VALUE\":" << (safeState * 4 + 1) << ",";
    json << "\"INTERVAL\":" << (safeState + 30) << ",";
    json << "\"WORKID\":\"work_" << fuzzText << "\",";
    json << "\"TRIGGER\":\"trigger_" << fuzzText << "\",";
    json << "\"CALLING_TYPE\":\"local\",";
    json << "\"CALLING_UID\":" << uid << ",";
    json << "\"CALLING_PID\":" << pid << ",";
    json << "\"TARGET_BUNDLE\":\"bundle_" << fuzzText << "\",";
    json << "\"TARGET_ABILITY\":\"ability_" << fuzzText << "\",";
    json << "\"CALLING_APP_UID\":" << (safeUid + 1) << ",";
    json << "\"RESULT\":" << state << ",";
    json << "\"CALLER_UID\":" << uid << ",";
    json << "\"CALLER_PID\":" << pid << ",";
    json << "\"SLOT_ID\":" << state << ",";
    json << "\"INDEX_ID\":" << (safeState + 1);
    json << "}";
    return json.str();
}

std::shared_ptr<HiSysEventRecord> MakeRecord(const std::string& json)
{
    return std::make_shared<HiSysEventRecord>(json);
}

class BatteryStatsListenerFuzzer {
public:
    BatteryStatsListenerFuzzer()
    {
        service_ = BatteryStatsService::GetInstance();
        if (service_ != nullptr) {
            service_->OnStart();
            StatsHelper::SetOnBattery(true);
        }
    }

    ~BatteryStatsListenerFuzzer()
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
        uint8_t eventIndex = ReadValue<uint8_t>(data, size, offset, 0);
        int32_t state = ReadValue<int32_t>(data, size, offset, 1);
        int16_t level = ReadValue<int16_t>(data, size, offset, 1);
        int32_t uid = ReadValue<int32_t>(data, size, offset, DEFAULT_UID);
        int32_t pid = ReadValue<int32_t>(data, size, offset, DEFAULT_PID);
        std::string fuzzText = MakeFuzzString(data, size, offset);

        listener_.OnEvent(nullptr);
        listener_.OnServiceDied();
        FuzzInvalidRecords(data, size, fuzzText);
        FuzzSelectedEvent(eventIndex, state, level, uid, pid, fuzzText);
        FuzzAllEventBranches(state, level, uid, pid, fuzzText);
    }

private:
    void DispatchJson(const std::string& json)
    {
        listener_.OnEvent(MakeRecord(json));
    }

    void DispatchEvent(const std::string& eventName, int32_t state, int16_t level, int32_t uid, int32_t pid,
        const std::string& fuzzText)
    {
        DispatchJson(BuildEventJson(eventName, state, level, uid, pid, fuzzText));
    }

    void FuzzInvalidRecords(const uint8_t* data, size_t size, const std::string& fuzzText)
    {
        DispatchJson("");
        DispatchJson("[]");
        DispatchJson("{\"domain_\":\"PowerStats\",\"name_\":\"UNKNOWN_EVENT\",\"STATE\":1}");
        std::string rawJson(reinterpret_cast<const char*>(data), std::min(size, MAX_FUZZ_STRING_SIZE));
        DispatchJson(rawJson);
        DispatchJson("{\"domain_\":\"PowerStats\",\"name_\":\"" + fuzzText + "\",\"STATE\":\"bad\"}");
    }

    void FuzzSelectedEvent(uint8_t eventIndex, int32_t state, int16_t level, int32_t uid, int32_t pid,
        const std::string& fuzzText)
    {
        const std::string& eventName = EVENT_NAMES[eventIndex % EVENT_NAMES.size()];
        DispatchEvent(eventName, state, level, uid, pid, fuzzText);
        if (eventName == StatsHiSysEvent::GNSS_STATE) {
            DispatchJson(BuildEventJson(eventName, state, level, uid, pid, fuzzText, true, fuzzText));
        }
    }

    void FuzzAllEventBranches(int32_t state, int16_t level, int32_t uid, int32_t pid, const std::string& fuzzText)
    {
        for (const auto& eventName : EVENT_NAMES) {
            DispatchEvent(eventName, state, level, uid, pid, fuzzText);
        }

        for (const auto& eventName : NUMERIC_STATE_EVENTS) {
            for (int32_t stateSeed : { -1, 0, 1, 2, 3, 4, 5, 6 }) {
                DispatchEvent(eventName, stateSeed, level, uid, pid, fuzzText);
            }
        }

        for (const std::string& gnssState : { "start", "stop", "invalid" }) {
            DispatchJson(BuildEventJson(StatsHiSysEvent::GNSS_STATE, state, level, uid, pid, fuzzText, true,
                gnssState));
        }

        DispatchEvent(StatsHiSysEvent::CAMERA_CONNECT, 1, level, uid, pid, fuzzText);
        DispatchEvent(StatsHiSysEvent::FLASHLIGHT_ON, 1, level, uid, pid, fuzzText);
        DispatchEvent(StatsHiSysEvent::FLASHLIGHT_OFF, 0, level, uid, pid, fuzzText);
        DispatchEvent(StatsHiSysEvent::CAMERA_DISCONNECT, 0, level, uid, pid, fuzzText);
    }

    OHOS::sptr<BatteryStatsService> service_ = nullptr;
    BatteryStatsListener listener_;
};

BatteryStatsListenerFuzzer g_fuzzer;
} // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    g_fuzzer.Fuzz(data, size);
    return 0;
}

