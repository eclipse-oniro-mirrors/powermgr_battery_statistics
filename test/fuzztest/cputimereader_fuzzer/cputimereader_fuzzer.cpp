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

#include "cputimereader_fuzzer.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>

#include "fuzzer/FuzzedDataProvider.h"

#include "battery_stats_service.h"
#include "cpu_time_reader.h"
#include "stats_helper.h"

using namespace OHOS::PowerMgr;

namespace {
constexpr int32_t MIN_UID = 0;
constexpr uint32_t MAX_CLUSTER_INDEX = 3;
constexpr uint32_t MAX_SPEED_INDEX = 7;
constexpr uint8_t MIN_API_ITERATIONS = 1;
constexpr uint8_t MAX_API_ITERATIONS = 4;

void InitializeFuzzer()
{
    auto service = BatteryStatsService::GetInstance();
    if (service != nullptr) {
        service->OnStart();
    }
    StatsHelper::SetOnBattery(true);
}

void ConsumePublicApiCall(FuzzedDataProvider& provider)
{
    CpuTimeReader reader;
    int32_t uid = std::max(provider.ConsumeIntegral<int32_t>(), MIN_UID);
    uint32_t cluster = provider.ConsumeIntegralInRange<uint32_t>(0, MAX_CLUSTER_INDEX);
    uint32_t speed = provider.ConsumeIntegralInRange<uint32_t>(0, MAX_SPEED_INDEX);
    StatsHelper::SetOnBattery(provider.ConsumeBool());

    (void)reader.GetUidCpuActiveTimeMs(uid);
    (void)reader.GetUidCpuClusterTimeMs(uid, cluster);
    (void)reader.GetUidCpuFreqTimeMs(uid, cluster, speed);
    (void)reader.GetUidCpuTimeMs(uid);
    std::string dumpResult;
    reader.DumpInfo(dumpResult, uid);
}
} // namespace

extern "C" int LLVMFuzzerInitialize(int* argc, char*** argv)
{
    (void)argc;
    (void)argv;
    InitializeFuzzer();
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    FuzzedDataProvider provider(data, size);
    uint8_t iterations = provider.ConsumeIntegralInRange<uint8_t>(MIN_API_ITERATIONS, MAX_API_ITERATIONS);
    for (uint8_t index = 0; index < iterations; ++index) {
        ConsumePublicApiCall(provider);
    }
    return 0;
}
