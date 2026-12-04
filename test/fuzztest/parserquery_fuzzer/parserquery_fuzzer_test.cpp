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

#define FUZZ_PROJECT_NAME "parserquery_fuzzer"

#include "battery_stats_service.h"
#include "battery_stats_parser.h"
#include "stats_utils.h"
#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>

using namespace OHOS::PowerMgr;

namespace {
constexpr size_t MIN_PARSER_DATA_SIZE = 4;
constexpr uint16_t MAX_LEVEL_VALUE = 255;
constexpr uint16_t MAX_CLUSTER_NUM = 16;
constexpr uint16_t MAX_SPEED_NUM = 32;
constexpr size_t MAX_TYPE_STRING_LEN = 32;
constexpr uint16_t LEVEL_STEP = 10;
constexpr uint16_t LEVEL_START = 0;
constexpr uint16_t CLUSTER_START = 0;
constexpr uint16_t SPEED_START = 0;
constexpr size_t MIN_TYPE_LEN = 1;
constexpr size_t INITIAL_OFFSET = 0;
constexpr int FUZZER_SUCCESS = 0;

std::vector<std::string> GetPredefinedTypeStrings()
{
    return {
        StatsUtils::CURRENT_BLUETOOTH_BR_ON,
        StatsUtils::CURRENT_BLUETOOTH_BR_SCAN,
        StatsUtils::CURRENT_BLUETOOTH_BLE_ON,
        StatsUtils::CURRENT_BLUETOOTH_BLE_SCAN,
        StatsUtils::CURRENT_WIFI_ON,
        StatsUtils::CURRENT_WIFI_SCAN,
        StatsUtils::CURRENT_RADIO_ON,
        StatsUtils::CURRENT_RADIO_DATA,
        StatsUtils::CURRENT_CAMERA_ON,
        StatsUtils::CURRENT_FLASHLIGHT_ON,
        StatsUtils::CURRENT_GNSS_ON,
        StatsUtils::CURRENT_SENSOR_GRAVITY,
        StatsUtils::CURRENT_SENSOR_PROXIMITY,
        StatsUtils::CURRENT_AUDIO_ON,
        StatsUtils::CURRENT_SCREEN_ON,
        StatsUtils::CURRENT_SCREEN_BRIGHTNESS,
        StatsUtils::CURRENT_CPU_AWAKE,
        StatsUtils::CURRENT_CPU_IDLE,
        StatsUtils::CURRENT_CPU_CLUSTER,
        StatsUtils::CURRENT_CPU_SPEED,
        StatsUtils::CURRENT_CPU_ACTIVE,
        StatsUtils::CURRENT_CPU_SUSPEND,
        StatsUtils::CURRENT_ALARM_ON,
        StatsUtils::CURRENT_INVALID
    };
}

void TestPredefinedQueries(const std::shared_ptr<BatteryStatsParser>& parser)
{
    auto typeStrings = GetPredefinedTypeStrings();

    for (const auto& type : typeStrings) {
        parser->GetAveragePowerMa(type);

        for (uint16_t level = LEVEL_START; level < MAX_LEVEL_VALUE; level += LEVEL_STEP) {
            parser->GetAveragePowerMa(type, level);
        }
    }
}

void TestClusterQueries(const std::shared_ptr<BatteryStatsParser>& parser)
{
    uint16_t clusterNum = parser->GetClusterNum();

    for (uint16_t cluster = CLUSTER_START; cluster < clusterNum && cluster < MAX_CLUSTER_NUM; cluster++) {
        uint16_t speedNum = parser->GetSpeedNum(cluster);

        for (uint16_t speed = SPEED_START; speed < speedNum && speed < MAX_SPEED_NUM; speed++) {
            std::string cpuSpeedType = StatsUtils::CURRENT_CPU_SPEED + std::to_string(cluster);
            parser->GetAveragePowerMa(cpuSpeedType, speed);
        }
    }
}

void TestFuzzedTypeString(
    const std::shared_ptr<BatteryStatsParser>& parser,
    const uint8_t* data,
    size_t size,
    size_t& offset)
{
    if (offset >= size) {
        return;
    }

    size_t typeLen = data[offset++] % MAX_TYPE_STRING_LEN;
    if (offset + typeLen > size || typeLen < MIN_TYPE_LEN) {
        return;
    }

    std::string fuzzedType(reinterpret_cast<const char*>(&data[offset]), typeLen);
    offset += typeLen;

    parser->GetAveragePowerMa(fuzzedType);

    if (offset < size) {
        uint16_t level = static_cast<uint16_t>(data[offset++]);
        parser->GetAveragePowerMa(fuzzedType, level);
    }
}

class ParserQueryFuzzer {
public:
    ParserQueryFuzzer()
    {
        service_ = BatteryStatsService::GetInstance();
        service_->OnStart();
    }

    ~ParserQueryFuzzer()
    {
        if (service_ != nullptr) {
            service_->OnStop();
        }
    }

    void FuzzParserQueries(const uint8_t* data, size_t size)
    {
        if (data == nullptr || size < MIN_PARSER_DATA_SIZE) {
            return;
        }

        auto parser = service_->GetBatteryStatsParser();
        if (parser == nullptr) {
            return;
        }

        size_t offset = INITIAL_OFFSET;

        // Test with fuzzed type strings
        while (offset + MIN_PARSER_DATA_SIZE <= size) {
            TestFuzzedTypeString(parser, data, size, offset);
        }

        // Test predefined queries
        TestPredefinedQueries(parser);

        // Test cluster queries
        TestClusterQueries(parser);

        // Test dump
        std::string dumpResult;
        parser->DumpInfo(dumpResult);
    }

private:
    OHOS::sptr<BatteryStatsService> service_ = nullptr;
};

ParserQueryFuzzer g_fuzzer;
}

/* Fuzzer entry point */
extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    g_fuzzer.FuzzParserQueries(data, size);
    return FUZZER_SUCCESS;
}
