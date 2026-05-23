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

#define FUZZ_PROJECT_NAME "entitypower_fuzzer"

#include "battery_stats_service.h"
#include "battery_stats_core.h"
#include "battery_stats_info.h"
#include "entities/battery_stats_entity.h"
#include "stats_utils.h"
#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>

using namespace OHOS::PowerMgr;

namespace {
constexpr size_t MIN_ENTITY_DATA_SIZE = 8;
constexpr size_t INT16_BYTES = sizeof(int16_t);
constexpr size_t INT32_BYTES = sizeof(int32_t);
constexpr uint8_t CONSUMPTION_TYPE_MOD = 18;
constexpr uint8_t STATS_TYPE_MOD = 32;
constexpr int8_t CONSUMPTION_TYPE_OFFSET = 17;
constexpr int32_t DEFAULT_UID = 0;
constexpr int16_t DEFAULT_LEVEL = 0;
constexpr uint8_t DEFAULT_TYPE_RAW = 0;
constexpr size_t INITIAL_OFFSET = 0;
constexpr int FUZZER_SUCCESS = 0;

std::vector<BatteryStatsInfo::ConsumptionType> GetAllConsumptionTypes()
{
    return {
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

std::vector<StatsUtils::StatsType> GetAllStatsTypes()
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
        StatsUtils::STATS_TYPE_CAMERA_FLASHLIGHT_ON,
        StatsUtils::STATS_TYPE_FLASHLIGHT_ON,
        StatsUtils::STATS_TYPE_GNSS_ON,
        StatsUtils::STATS_TYPE_SENSOR_GRAVITY_ON,
        StatsUtils::STATS_TYPE_SENSOR_PROXIMITY_ON,
        StatsUtils::STATS_TYPE_AUDIO_ON,
        StatsUtils::STATS_TYPE_SCREEN_ON,
        StatsUtils::STATS_TYPE_SCREEN_BRIGHTNESS,
        StatsUtils::STATS_TYPE_WAKELOCK_HOLD,
        StatsUtils::STATS_TYPE_CPU_CLUSTER,
        StatsUtils::STATS_TYPE_CPU_SPEED,
        StatsUtils::STATS_TYPE_CPU_ACTIVE,
        StatsUtils::STATS_TYPE_ALARM
    };
}

void TestEntityMethods(
    const std::shared_ptr<BatteryStatsEntity>& entity,
    int32_t uid,
    int16_t level,
    StatsUtils::StatsType statsType)
{
    if (entity == nullptr) {
        return;
    }

    // Test power calculations
    entity->GetEntityPowerMah(uid);
    entity->GetStatsPowerMah(statsType, uid);

    // Test time and data queries
    entity->GetActiveTimeMs(statsType, level);
    entity->GetActiveTimeMs(uid, statsType, level);
    entity->GetTrafficByte(statsType, uid);
    entity->GetConsumptionCount(statsType, uid);

    // Test CPU time
    entity->GetCpuTimeMs(uid);

    // Test timer operations
    entity->GetOrCreateTimer(statsType, level);
    entity->GetOrCreateTimer(uid, statsType, level);

    // Test counter operations
    entity->GetOrCreateCounter(statsType, uid);

    // Test UID operations
    entity->UpdateUidMap(uid);
    entity->GetUids();

    // Test dump
    std::string dumpResult;
    entity->DumpInfo(dumpResult, uid);
}

class EntityPowerFuzzer {
public:
    EntityPowerFuzzer()
    {
        service_ = BatteryStatsService::GetInstance();
        service_->OnStart();
    }

    ~EntityPowerFuzzer()
    {
        if (service_ != nullptr) {
            service_->OnStop();
        }
    }

    void FuzzEntityPower(const uint8_t* data, size_t size)
    {
        if (data == nullptr || size < MIN_ENTITY_DATA_SIZE) {
            return;
        }

        auto core = service_->GetBatteryStatsCore();
        if (core == nullptr) {
            return;
        }

        size_t offset = INITIAL_OFFSET;

        // Extract parameters from fuzz data
        int32_t uid = DEFAULT_UID;
        int16_t level = DEFAULT_LEVEL;
        uint8_t typeRaw = DEFAULT_TYPE_RAW;
        uint8_t statsTypeRaw = DEFAULT_TYPE_RAW;

        if (offset + INT32_BYTES <= size) {
            uid = *reinterpret_cast<const int32_t*>(&data[offset]);
            offset += INT32_BYTES;
        }

        if (offset + INT16_BYTES <= size) {
            level = *reinterpret_cast<const int16_t*>(&data[offset]);
            offset += INT16_BYTES;
        }

        if (offset < size) {
            typeRaw = data[offset++];
        }

        if (offset < size) {
            statsTypeRaw = data[offset++];
        }

        // Test with fuzzed consumption type
        auto consumptionType = static_cast<BatteryStatsInfo::ConsumptionType>(
            typeRaw % CONSUMPTION_TYPE_MOD - CONSUMPTION_TYPE_OFFSET);
        auto statsType = static_cast<StatsUtils::StatsType>(statsTypeRaw % STATS_TYPE_MOD);

        auto entity = core->GetEntity(consumptionType);
        TestEntityMethods(entity, uid, level, statsType);

        // Test all consumption types
        FuzzAllConsumptionTypes(core, uid, level);

        // Test static methods
        TestStaticMethods();

        // Compute and reset
        core->ComputePower();
        core->Reset();
    }

private:
    void FuzzAllConsumptionTypes(
        const std::shared_ptr<BatteryStatsCore>& core,
        int32_t uid,
        int16_t level)
    {
        auto consumptionTypes = GetAllConsumptionTypes();
        auto statsTypes = GetAllStatsTypes();

        for (const auto& consumptionType : consumptionTypes) {
            auto entity = core->GetEntity(consumptionType);
            if (entity == nullptr) {
                continue;
            }

            entity->GetConsumptionType();
            entity->Calculate(uid);
            entity->GetEntityPowerMah(uid);

            for (const auto& statsType : statsTypes) {
                entity->GetActiveTimeMs(statsType, level);
                entity->GetStatsPowerMah(statsType, uid);
            }

            entity->Reset();
        }
    }

    void TestStaticMethods()
    {
        BatteryStatsEntity::GetTotalPowerMah();
        BatteryStatsEntity::GetStatsInfoList();
        BatteryStatsEntity::ResetStatsEntity();
    }

    OHOS::sptr<BatteryStatsService> service_ = nullptr;
};

EntityPowerFuzzer g_fuzzer;
}

/* Fuzzer entry point */
extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    g_fuzzer.FuzzEntityPower(data, size);
    return FUZZER_SUCCESS;
}
