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
constexpr int64_t TYPE_MOD_BASE = 8;
constexpr int64_t LOG_LEVEL_MOD_BASE = 5;
constexpr int64_t RATIO_MOD_BASE = 100;
constexpr double RATIO_DIVISOR = 10.0;
constexpr int64_t VOLTAGE_MULTIPLIER = 10;
constexpr int64_t HEALTH_OFFSET = 2;
constexpr int64_t TEMPERATURE_MULTIPLIER = 3;
constexpr int64_t TEMPERATURE_OFFSET = 20;
constexpr int64_t VALUE_MULTIPLIER = 4;
constexpr int64_t INTERVAL_OFFSET = 30;

struct EventContext {
    std::string eventName;
    int32_t state = 0;
    int16_t level = 0;
    int32_t uid = DEFAULT_UID;
    int32_t pid = DEFAULT_PID;
    std::string fuzzText;
    bool useStringState = false;
    std::string stringState;
};

struct ListenerInput {
    uint8_t eventIndex = 0;
    EventContext context;
};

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
    std::copy_n(data + offset, sizeof(T), reinterpret_cast<uint8_t*>(&value));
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

void AppendBaseEventJson(std::ostringstream& json, const EventContext& context)
{
    json << "{";
    json << "\"domain_\":\"PowerStats\",";
    json << "\"name_\":\"" << context.eventName << "\",";
    json << "\"type_\":" << DEFAULT_EVENT_TYPE << ",";
    json << "\"UID\":" << context.uid << ",";
    json << "\"PID\":" << context.pid << ",";
    if (context.useStringState) {
        json << "\"STATE\":\"" << context.stringState << "\",";
    } else {
        json << "\"STATE\":" << context.state << ",";
    }
}

void AppendPowerEventJson(std::ostringstream& json, const EventContext& context)
{
    int64_t safeState = context.state;
    json << "\"ID\":\"device_" << context.fuzzText << "\",";
    json << "\"TYPE\":" << ((safeState % TYPE_MOD_BASE + TYPE_MOD_BASE) % TYPE_MOD_BASE) << ",";
    json << "\"NAME\":\"name_" << context.fuzzText << "\",";
    json << "\"LOG_LEVEL\":" << ((safeState % LOG_LEVEL_MOD_BASE + LOG_LEVEL_MOD_BASE) % LOG_LEVEL_MOD_BASE) << ",";
    json << "\"TAG\":\"tag_" << context.fuzzText << "\",";
    json << "\"MESSAGE\":\"message_" << context.fuzzText << "\",";
    json << "\"BRIGHTNESS\":" << context.level << ",";
    json << "\"REASON\":\"reason_" << context.fuzzText << "\",";
    json << "\"NIT\":" << (context.level + 1) << ",";
    json << "\"RATIO\":" << (static_cast<double>((safeState % RATIO_MOD_BASE + RATIO_MOD_BASE) % RATIO_MOD_BASE) /
        RATIO_DIVISOR) << ",";
    json << "\"LEVEL\":" << context.level << ",";
    json << "\"CHARGER\":" << context.state << ",";
    json << "\"VOLTAGE\":" << (safeState * VOLTAGE_MULTIPLIER + 1) << ",";
    json << "\"HEALTH\":" << (safeState + HEALTH_OFFSET) << ",";
    json << "\"TEMPERATURE\":" << (safeState * TEMPERATURE_MULTIPLIER + TEMPERATURE_OFFSET) << ",";
    json << "\"ACTION\":\"action_" << context.fuzzText << "\",";
    json << "\"VALUE\":" << (safeState * VALUE_MULTIPLIER + 1) << ",";
    json << "\"INTERVAL\":" << (safeState + INTERVAL_OFFSET) << ",";
    json << "\"WORKID\":\"work_" << context.fuzzText << "\",";
    json << "\"TRIGGER\":\"trigger_" << context.fuzzText << "\",";
}

void AppendCallerEventJson(std::ostringstream& json, const EventContext& context)
{
    int64_t safeState = context.state;
    int64_t safeUid = context.uid;
    json << "\"CALLING_TYPE\":\"local\",";
    json << "\"CALLING_UID\":" << context.uid << ",";
    json << "\"CALLING_PID\":" << context.pid << ",";
    json << "\"TARGET_BUNDLE\":\"bundle_" << context.fuzzText << "\",";
    json << "\"TARGET_ABILITY\":\"ability_" << context.fuzzText << "\",";
    json << "\"CALLING_APP_UID\":" << (safeUid + 1) << ",";
    json << "\"RESULT\":" << context.state << ",";
    json << "\"CALLER_UID\":" << context.uid << ",";
    json << "\"CALLER_PID\":" << context.pid << ",";
    json << "\"SLOT_ID\":" << context.state << ",";
    json << "\"INDEX_ID\":" << (safeState + 1);
    json << "}";
}

std::string BuildEventJson(const EventContext& context)
{
    std::ostringstream json;
    AppendBaseEventJson(json, context);
    AppendPowerEventJson(json, context);
    AppendCallerEventJson(json, context);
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

        ListenerInput input = BuildInput(data, size);

        listener_.OnEvent(nullptr);
        listener_.OnServiceDied();
        FuzzInvalidRecords(data, size, input.context.fuzzText);
        FuzzSelectedEvent(input);
        FuzzAllEventBranches(input.context);
    }

private:
    ListenerInput BuildInput(const uint8_t* data, size_t size) const
    {
        size_t offset = 0;
        ListenerInput input;
        input.eventIndex = ReadValue<uint8_t>(data, size, offset, 0);
        input.context.state = ReadValue<int32_t>(data, size, offset, 1);
        input.context.level = ReadValue<int16_t>(data, size, offset, 1);
        input.context.uid = ReadValue<int32_t>(data, size, offset, DEFAULT_UID);
        input.context.pid = ReadValue<int32_t>(data, size, offset, DEFAULT_PID);
        input.context.fuzzText = MakeFuzzString(data, size, offset);
        return input;
    }

    void DispatchJson(const std::string& json)
    {
        listener_.OnEvent(MakeRecord(json));
    }

    void DispatchEvent(const EventContext& context)
    {
        DispatchJson(BuildEventJson(context));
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

    void FuzzSelectedEvent(const ListenerInput& input)
    {
        EventContext eventContext = input.context;
        eventContext.eventName = EVENT_NAMES[input.eventIndex % EVENT_NAMES.size()];
        DispatchEvent(eventContext);
        if (eventContext.eventName == StatsHiSysEvent::GNSS_STATE) {
            eventContext.useStringState = true;
            eventContext.stringState = input.context.fuzzText;
            DispatchJson(BuildEventJson(eventContext));
        }
    }

    void FuzzAllEventBranches(const EventContext& context)
    {
        DispatchAllEvents(context);
        DispatchStateEvents(context);
        DispatchGnssStringStates(context);
        DispatchCameraSequence(context);
    }

    void DispatchAllEvents(const EventContext& context)
    {
        for (const auto& eventName : EVENT_NAMES) {
            EventContext eventContext = context;
            eventContext.eventName = eventName;
            DispatchEvent(eventContext);
        }
    }

    void DispatchStateEvents(const EventContext& context)
    {
        for (const auto& eventName : NUMERIC_STATE_EVENTS) {
            for (int32_t stateSeed : { -1, 0, 1, 2, 3, 4, 5, 6 }) {
                EventContext eventContext = context;
                eventContext.eventName = eventName;
                eventContext.state = stateSeed;
                DispatchEvent(eventContext);
            }
        }
    }

    void DispatchGnssStringStates(const EventContext& context)
    {
        for (const std::string& gnssState : { "start", "stop", "invalid" }) {
            EventContext eventContext = context;
            eventContext.eventName = StatsHiSysEvent::GNSS_STATE;
            eventContext.useStringState = true;
            eventContext.stringState = gnssState;
            DispatchJson(BuildEventJson(eventContext));
        }
    }

    void DispatchCameraSequence(const EventContext& context)
    {
        for (const auto& item : {
            std::pair<const char*, int32_t>(StatsHiSysEvent::CAMERA_CONNECT, 1),
            std::pair<const char*, int32_t>(StatsHiSysEvent::FLASHLIGHT_ON, 1),
            std::pair<const char*, int32_t>(StatsHiSysEvent::FLASHLIGHT_OFF, 0),
            std::pair<const char*, int32_t>(StatsHiSysEvent::CAMERA_DISCONNECT, 0),
        }) {
            EventContext eventContext = context;
            eventContext.eventName = item.first;
            eventContext.state = item.second;
            DispatchEvent(eventContext);
        }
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

