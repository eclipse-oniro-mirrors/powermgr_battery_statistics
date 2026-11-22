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

#include "batterystatslistener_fuzzer.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "fuzzer/FuzzedDataProvider.h"

#include "battery_stats_listener.h"
#include "battery_stats_service.h"
#include "hisysevent_record.h"
#include "stats_helper.h"
#include "stats_hisysevent.h"
#include "stats_types.h"

using namespace OHOS::HiviewDFX;
using namespace OHOS::PowerMgr;

namespace {
constexpr size_t MAX_FUZZ_STRING_SIZE = 64;
constexpr size_t MAX_RAW_JSON_SIZE = 64;
constexpr int16_t MIN_LEVEL = 0;
constexpr int16_t MAX_LEVEL = 255;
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
constexpr uint8_t MIN_LISTENER_CALLS = 1;
constexpr uint8_t MAX_LISTENER_CALLS = 8;
constexpr int32_t FIXED_UID = 1000;
constexpr int32_t FIXED_PID = 2000;
constexpr int16_t FIXED_LEVEL = 100;

struct EventContext {
    std::string eventName;
    int32_t state = 0;
    int16_t level = 0;
    int32_t uid = 0;
    int32_t pid = 0;
    std::string fuzzText;
    bool useStringState = false;
    std::string stringState;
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
    json << "\"RATIO\":"
         << (static_cast<double>((safeState % RATIO_MOD_BASE + RATIO_MOD_BASE) % RATIO_MOD_BASE) / RATIO_DIVISOR)
         << ",";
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
    void Initialize()
    {
        service_ = BatteryStatsService::GetInstance();
        if (service_ != nullptr) {
            service_->OnStart();
        }
        StatsHelper::SetOnBattery(true);
        DispatchFixedScenarios();
    }

    void Fuzz(FuzzedDataProvider& provider)
    {
        uint8_t callCount = provider.ConsumeIntegralInRange<uint8_t>(MIN_LISTENER_CALLS, MAX_LISTENER_CALLS);
        for (uint8_t index = 0; index < callCount; ++index) {
            EventContext context = ConsumeEventContext(provider);
            DispatchEvent(context);
            if (context.eventName == StatsHiSysEvent::GNSS_STATE) {
                context.useStringState = true;
                context.stringState = EscapeJsonString(provider.ConsumeRandomLengthString(MAX_FUZZ_STRING_SIZE));
                DispatchJson(BuildEventJson(context));
            }
        }
        std::string rawJson = provider.ConsumeRandomLengthString(MAX_RAW_JSON_SIZE);
        DispatchJson(rawJson);
    }

private:
    EventContext ConsumeEventContext(FuzzedDataProvider& provider)
    {
        EventContext context;
        context.eventName = EVENT_NAMES[provider.ConsumeIntegral<uint8_t>() % EVENT_NAMES.size()];
        context.state = provider.ConsumeIntegral<int32_t>();
        context.level = provider.ConsumeIntegralInRange<int16_t>(MIN_LEVEL, MAX_LEVEL);
        context.uid = provider.ConsumeIntegral<int32_t>();
        context.pid = provider.ConsumeIntegral<int32_t>();
        context.fuzzText = EscapeJsonString(provider.ConsumeRandomLengthString(MAX_FUZZ_STRING_SIZE));
        return context;
    }

    void DispatchJson(const std::string& json)
    {
        listener_.OnEvent(MakeRecord(json));
    }

    void DispatchEvent(const EventContext& context)
    {
        DispatchJson(BuildEventJson(context));
    }

    void DispatchFixedScenarios()
    {
        listener_.OnEvent(nullptr);
        listener_.OnServiceDied();

        DispatchJson("");
        DispatchJson("[]");
        DispatchJson("{\"domain_\":\"PowerStats\",\"name_\":\"UNKNOWN_EVENT\",\"STATE\":1}");
        DispatchJson("{\"domain_\":\"PowerStats\",\"name_\":\"UNKNOWN_EVENT\",\"STATE\":\"bad\"}");

        for (const std::string& gnssState : {"start", "stop", "invalid"}) {
            EventContext gnssContext = BuildFixedContext(StatsHiSysEvent::GNSS_STATE);
            gnssContext.useStringState = true;
            gnssContext.stringState = gnssState;
            DispatchJson(BuildEventJson(gnssContext));
        }

        for (const auto& eventName : NUMERIC_STATE_EVENTS) {
            for (int32_t stateSeed : {-1, 0, 1, 2, 3, 4, 5, 6}) {
                EventContext stateContext = BuildFixedContext(eventName);
                stateContext.state = stateSeed;
                DispatchEvent(stateContext);
            }
        }

        for (const auto& item : {
                 std::pair<const char*, int32_t>(StatsHiSysEvent::CAMERA_CONNECT, 1),
                 std::pair<const char*, int32_t>(StatsHiSysEvent::FLASHLIGHT_ON, 1),
                 std::pair<const char*, int32_t>(StatsHiSysEvent::FLASHLIGHT_OFF, 0),
                 std::pair<const char*, int32_t>(StatsHiSysEvent::CAMERA_DISCONNECT, 0),
             }) {
            EventContext cameraContext = BuildFixedContext(item.first);
            cameraContext.state = item.second;
            DispatchEvent(cameraContext);
        }
    }

    EventContext BuildFixedContext(const std::string& eventName)
    {
        EventContext context;
        context.eventName = eventName;
        context.uid = FIXED_UID;
        context.pid = FIXED_PID;
        context.level = FIXED_LEVEL;
        context.fuzzText = "fixed";
        return context;
    }

    OHOS::sptr<BatteryStatsService> service_ = nullptr;
    BatteryStatsListener listener_;
};

BatteryStatsListenerFuzzer* g_listenerFuzzer = nullptr;
} // namespace

extern "C" int LLVMFuzzerInitialize(int* argc, char*** argv)
{
    (void)argc;
    (void)argv;
    static BatteryStatsListenerFuzzer fuzzer;
    g_listenerFuzzer = &fuzzer;
    fuzzer.Initialize();
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    FuzzedDataProvider provider(data, size);
    g_listenerFuzzer->Fuzz(provider);
    return 0;
}
