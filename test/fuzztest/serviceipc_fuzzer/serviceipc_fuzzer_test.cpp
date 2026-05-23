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

#define FUZZ_PROJECT_NAME "serviceipc_fuzzer"

#include "battery_stats_service.h"
#include "battery_stats_info.h"
#include "stats_utils.h"
#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>

using namespace OHOS::PowerMgr;

namespace {
constexpr size_t MIN_IPC_DATA_SIZE = sizeof(int32_t);
constexpr size_t INT32_BYTES = sizeof(int32_t);
constexpr uint8_t CONSUMPTION_TYPE_MOD = 18;
constexpr uint8_t STATS_TYPE_MOD = 32;
constexpr uint8_t IPC_OPERATION_COUNT = 10;
constexpr size_t MAX_ARGS_COUNT = 5;
constexpr size_t MAX_ARG_LENGTH = 16;
constexpr uint8_t BOOL_MASK = 0x01;
constexpr size_t MIN_ARG_LEN = 1;
constexpr size_t EXTRA_OFFSET_SIZE = 1;
constexpr uint8_t IPC_GET_BATTERY_STATS = 0;
constexpr uint8_t IPC_GET_APP_STATS_MAH = 1;
constexpr uint8_t IPC_GET_APP_STATS_PERCENT = 2;
constexpr uint8_t IPC_GET_PART_STATS_MAH = 3;
constexpr uint8_t IPC_GET_PART_STATS_PERCENT = 4;
constexpr uint8_t IPC_GET_TIME_AND_DATA = 5;
constexpr uint8_t IPC_SET_ON_BATTERY = 6;
constexpr uint8_t IPC_RESET = 7;
constexpr uint8_t IPC_SHELL_DUMP = 8;
constexpr uint8_t IPC_DIRECT_METHODS = 9;
constexpr size_t INITIAL_OFFSET = 0;
constexpr int32_t DEFAULT_ERROR = 0;
constexpr double DEFAULT_STATS_VALUE = 0.0;
constexpr uint64_t DEFAULT_TOTAL_VALUE = 0;
constexpr size_t LOOP_START_INDEX = 0;
constexpr int FUZZER_SUCCESS = 0;

void TestGetBatteryStatsIpc(const OHOS::sptr<BatteryStatsService>& service)
{
    ParcelableBatteryStatsList batteryStats;
    int32_t tempError = DEFAULT_ERROR;
    service->GetBatteryStatsIpc(batteryStats, tempError);
}

void TestGetAppStatsMahIpc(const OHOS::sptr<BatteryStatsService>& service, int32_t uid)
{
    double appStatsMah = DEFAULT_STATS_VALUE;
    int32_t tempError = DEFAULT_ERROR;
    service->GetAppStatsMahIpc(uid, appStatsMah, tempError);
}

void TestGetAppStatsPercentIpc(const OHOS::sptr<BatteryStatsService>& service, int32_t uid)
{
    double appStatsPercent = DEFAULT_STATS_VALUE;
    int32_t tempError = DEFAULT_ERROR;
    service->GetAppStatsPercentIpc(uid, appStatsPercent, tempError);
}

void TestGetPartStatsMahIpc(const OHOS::sptr<BatteryStatsService>& service, int32_t type)
{
    double partStatsMah = DEFAULT_STATS_VALUE;
    int32_t tempError = DEFAULT_ERROR;
    service->GetPartStatsMahIpc(type, partStatsMah, tempError);
}

void TestGetPartStatsPercentIpc(const OHOS::sptr<BatteryStatsService>& service, int32_t type)
{
    double partStatsPercent = DEFAULT_STATS_VALUE;
    int32_t tempError = DEFAULT_ERROR;
    service->GetPartStatsPercentIpc(type, partStatsPercent, tempError);
}

void TestGetTotalTimeSecondIpc(
    const OHOS::sptr<BatteryStatsService>& service,
    int32_t statsType,
    int32_t uid)
{
    uint64_t totalTimeSecond = DEFAULT_TOTAL_VALUE;
    service->GetTotalTimeSecondIpc(statsType, uid, totalTimeSecond);
}

void TestGetTotalDataBytesIpc(
    const OHOS::sptr<BatteryStatsService>& service,
    int32_t statsType,
    int32_t uid)
{
    uint64_t totalDataBytes = DEFAULT_TOTAL_VALUE;
    service->GetTotalDataBytesIpc(statsType, uid, totalDataBytes);
}

void TestSetOnBatteryIpc(const OHOS::sptr<BatteryStatsService>& service, bool isOnBattery)
{
    service->SetOnBatteryIpc(isOnBattery);
}

void TestResetIpc(const OHOS::sptr<BatteryStatsService>& service)
{
    service->ResetIpc();
}

void TestShellDumpIpc(
    const OHOS::sptr<BatteryStatsService>& service,
    const uint8_t* data,
    size_t size,
    size_t& offset)
{
    std::vector<std::string> args;
    std::string dumpShell;

    // Generate args from fuzz data
    if (offset < size) {
        size_t argsCount = data[offset++] % MAX_ARGS_COUNT;
        for (size_t i = LOOP_START_INDEX; i < argsCount && offset < size; i++) {
            size_t argLen = data[offset++] % MAX_ARG_LENGTH;
            if (offset + argLen <= size && argLen >= MIN_ARG_LEN) {
                std::string arg(reinterpret_cast<const char*>(&data[offset]), argLen);
                args.push_back(arg);
                offset += argLen;
            }
        }
    }

    uint32_t argc = static_cast<uint32_t>(args.size());
    service->ShellDumpIpc(args, argc, dumpShell);
}

class ServiceIpcFuzzer {
public:
    ServiceIpcFuzzer()
    {
        service_ = BatteryStatsService::GetInstance();
        service_->OnStart();
    }

    ~ServiceIpcFuzzer()
    {
        if (service_ != nullptr) {
            service_->OnStop();
        }
    }

    void FuzzServiceIpc(const uint8_t* data, size_t size)
    {
        if (data == nullptr || size < MIN_IPC_DATA_SIZE) {
            return;
        }

        size_t offset = INITIAL_OFFSET;

        while (offset + INT32_BYTES <= size) {
            uint8_t operation = data[offset++] % IPC_OPERATION_COUNT;
            DispatchOperation(operation, data, size, offset);
        }

        // Additional comprehensive tests
        TestAllConsumptionTypes();
        TestAllStatsTypes(data, size);
    }

private:
    void DispatchAppStatsOps(uint8_t operation, const uint8_t* data, size_t size, size_t& offset)
    {
        if (offset + INT32_BYTES > size) {
            return;
        }
        int32_t uid = *reinterpret_cast<const int32_t*>(&data[offset]);
        offset += INT32_BYTES;
        if (operation == IPC_GET_APP_STATS_MAH) {
            TestGetAppStatsMahIpc(service_, uid);
        } else {
            TestGetAppStatsPercentIpc(service_, uid);
        }
    }

    void DispatchPartStatsOps(uint8_t operation, const uint8_t* data, size_t size, size_t& offset)
    {
        if (offset >= size) {
            return;
        }
        int32_t type = data[offset++] % CONSUMPTION_TYPE_MOD;
        if (operation == IPC_GET_PART_STATS_MAH) {
            TestGetPartStatsMahIpc(service_, type);
        } else {
            TestGetPartStatsPercentIpc(service_, type);
        }
    }

    void DispatchOperation(uint8_t operation, const uint8_t* data, size_t size, size_t& offset)
    {
        switch (operation) {
            case IPC_GET_BATTERY_STATS:
                TestGetBatteryStatsIpc(service_);
                break;
            case IPC_GET_APP_STATS_MAH:
            case IPC_GET_APP_STATS_PERCENT:
                DispatchAppStatsOps(operation, data, size, offset);
                break;
            case IPC_GET_PART_STATS_MAH:
            case IPC_GET_PART_STATS_PERCENT:
                DispatchPartStatsOps(operation, data, size, offset);
                break;
            case IPC_GET_TIME_AND_DATA:
                DispatchTimeAndDataOps(data, size, offset);
                break;
            case IPC_SET_ON_BATTERY:
                if (offset < size) {
                    bool isOnBattery = (data[offset++] & BOOL_MASK) != 0;
                    TestSetOnBatteryIpc(service_, isOnBattery);
                }
                break;
            case IPC_RESET:
                TestResetIpc(service_);
                break;
            case IPC_SHELL_DUMP:
                TestShellDumpIpc(service_, data, size, offset);
                break;
            case IPC_DIRECT_METHODS:
                TestDirectServiceMethods(data, size, offset);
                break;
            default:
                break;
        }
    }

    void DispatchTimeAndDataOps(const uint8_t* data, size_t size, size_t& offset)
    {
        if (offset + INT32_BYTES + EXTRA_OFFSET_SIZE <= size) {
            int32_t statsType = data[offset++] % STATS_TYPE_MOD;
            int32_t uid = *reinterpret_cast<const int32_t*>(&data[offset]);
            offset += INT32_BYTES;
            TestGetTotalTimeSecondIpc(service_, statsType, uid);
            TestGetTotalDataBytesIpc(service_, statsType, uid);
        }
    }

    void TestDirectServiceMethods(const uint8_t* data, size_t size, size_t& offset)
    {
        if (offset + INT32_BYTES <= size) {
            int32_t uid = *reinterpret_cast<const int32_t*>(&data[offset]);
            offset += INT32_BYTES;

            service_->GetAppStatsMah(uid);
            service_->GetAppStatsPercent(uid);
        }

        service_->GetBatteryStats();
        service_->IsServiceReady();
    }

    void TestAllConsumptionTypes()
    {
        std::vector<BatteryStatsInfo::ConsumptionType> types = {
            BatteryStatsInfo::CONSUMPTION_TYPE_INVALID,
            BatteryStatsInfo::CONSUMPTION_TYPE_APP,
            BatteryStatsInfo::CONSUMPTION_TYPE_BLUETOOTH,
            BatteryStatsInfo::CONSUMPTION_TYPE_IDLE,
            BatteryStatsInfo::CONSUMPTION_TYPE_PHONE,
            BatteryStatsInfo::CONSUMPTION_TYPE_SCREEN,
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

        for (const auto& type : types) {
            service_->GetPartStatsMah(type);
            service_->GetPartStatsPercent(type);
        }
    }

    void TestAllStatsTypes(const uint8_t* data, size_t size)
    {
        std::vector<StatsUtils::StatsType> statsTypes = {
            StatsUtils::STATS_TYPE_BLUETOOTH_BR_ON,
            StatsUtils::STATS_TYPE_BLUETOOTH_BLE_ON,
            StatsUtils::STATS_TYPE_WIFI_ON,
            StatsUtils::STATS_TYPE_WIFI_SCAN,
            StatsUtils::STATS_TYPE_PHONE_ACTIVE,
            StatsUtils::STATS_TYPE_CAMERA_ON,
            StatsUtils::STATS_TYPE_FLASHLIGHT_ON,
            StatsUtils::STATS_TYPE_GNSS_ON,
            StatsUtils::STATS_TYPE_AUDIO_ON,
            StatsUtils::STATS_TYPE_SCREEN_ON,
            StatsUtils::STATS_TYPE_WAKELOCK_HOLD,
            StatsUtils::STATS_TYPE_ALARM
        };

        int32_t testUid = StatsUtils::INVALID_VALUE;
        if (size >= INT32_BYTES) {
            testUid = *reinterpret_cast<const int32_t*>(data);
        }

        for (const auto& statsType : statsTypes) {
            service_->GetTotalTimeSecond(statsType, testUid);
            service_->GetTotalDataBytes(statsType, testUid);
        }
    }

    OHOS::sptr<BatteryStatsService> service_ = nullptr;
};

ServiceIpcFuzzer g_fuzzer;
}

/* Fuzzer entry point */
extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    g_fuzzer.FuzzServiceIpc(data, size);
    return FUZZER_SUCCESS;
}
