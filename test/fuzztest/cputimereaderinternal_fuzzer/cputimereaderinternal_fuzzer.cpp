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

#include "cputimereaderinternal_fuzzer.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "fuzzer/FuzzedDataProvider.h"

#include "battery_stats_service.h"
#include "cpu_time_reader.h"
#include "stats_helper.h"

using namespace OHOS::PowerMgr;

namespace {
constexpr int32_t MIN_UID = 0;
constexpr int64_t MAX_TOKEN_VALUE = 100;
constexpr uint8_t MIN_CLUSTER_COUNT = 1;
constexpr uint8_t MAX_CLUSTER_COUNT = 4;
constexpr uint16_t MIN_CORE_PER_CLUSTER = 1;
constexpr uint16_t MAX_CORE_PER_CLUSTER = 4;
constexpr size_t FALLBACK_PARSER_TOKEN_COUNT = 64;
constexpr size_t ACTIVE_TIME_TOKEN_COUNT = 4;
constexpr size_t UID_TIME_TOKEN_COUNT = 2;
constexpr int64_t FREQ_TIME_DELTA = 10;
constexpr int64_t BASE_TIME_VALUE = 1;
constexpr int64_t ACTIVE_TIME_LARGE_BASE = 50;
constexpr int64_t CLUSTER_TIME_LARGE_BASE = 60;
constexpr int64_t FREQ_TIME_LARGE_BASE = 70;
constexpr int64_t UID_TIME_LARGE_BASE = 80;
constexpr uint32_t MAX_WAKELOCK_COUNT = 1;
constexpr uint8_t MIN_INTERNAL_ITERATIONS = 1;
constexpr uint8_t MAX_INTERNAL_ITERATIONS = 2;

std::string JoinNumbers(const std::vector<int64_t>& values)
{
    std::ostringstream stream;
    for (size_t i = 0; i < values.size(); ++i) {
        if (i > 0) {
            stream << " ";
        }
        stream << values[i];
    }
    return stream.str();
}

std::vector<int64_t> BuildNumbers(FuzzedDataProvider& provider, size_t count, int64_t base)
{
    std::vector<int64_t> values;
    values.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        values.push_back(base + provider.ConsumeIntegralInRange<int64_t>(0, MAX_TOKEN_VALUE));
    }
    return values;
}

std::vector<uint16_t> BuildClusters(FuzzedDataProvider& provider)
{
    uint8_t clusterCount = provider.ConsumeIntegralInRange<uint8_t>(MIN_CLUSTER_COUNT, MAX_CLUSTER_COUNT);
    std::vector<uint16_t> clusters;
    clusters.reserve(clusterCount);
    for (uint8_t i = 0; i < clusterCount; ++i) {
        clusters.push_back(provider.ConsumeIntegralInRange<uint16_t>(MIN_CORE_PER_CLUSTER, MAX_CORE_PER_CLUSTER));
    }
    return clusters;
}

std::string BuildPolicyLine(const std::vector<uint16_t>& clusters)
{
    std::ostringstream stream;
    for (size_t i = 0; i < clusters.size(); ++i) {
        if (i > 0) {
            stream << " ";
        }
        stream << "policy" << i << " " << clusters[i];
    }
    return stream.str();
}

std::vector<std::string> BuildFreqTokens(FuzzedDataProvider& provider, size_t count, int64_t base)
{
    std::vector<std::string> tokens;
    tokens.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        tokens.push_back(std::to_string(base + provider.ConsumeIntegralInRange<int64_t>(0, MAX_TOKEN_VALUE)));
    }
    return tokens;
}

size_t GetParserFreqTokenCount(const OHOS::sptr<BatteryStatsService>& service)
{
    if (service == nullptr || service->GetBatteryStatsParser() == nullptr) {
        return FALLBACK_PARSER_TOKEN_COUNT;
    }
    size_t count = 0;
    auto parser = service->GetBatteryStatsParser();
    for (uint16_t cluster = 0; cluster < parser->GetClusterNum(); ++cluster) {
        count += parser->GetSpeedNum(cluster);
    }
    return std::max<size_t>(count, 1);
}

size_t SumClusterCores(const std::vector<uint16_t>& clusters)
{
    size_t tokenCount = 0;
    for (uint16_t coreCount : clusters) {
        tokenCount += coreCount;
    }
    return tokenCount;
}

class CpuTimeReaderInternalFuzzer {
public:
    void Initialize()
    {
        service_ = BatteryStatsService::GetInstance();
        if (service_ != nullptr) {
            service_->OnStart();
        }
        StatsHelper::SetOnBattery(true);
        ExerciseSplitOnce();
    }

    void Fuzz(FuzzedDataProvider& provider)
    {
        uint8_t iterations = provider.ConsumeIntegralInRange<uint8_t>(MIN_INTERNAL_ITERATIONS, MAX_INTERNAL_ITERATIONS);
        for (uint8_t index = 0; index < iterations; ++index) {
            CpuTimeReader reader;
            FuzzActiveTime(reader, provider);
            FuzzClusterTime(reader, provider);
            FuzzFreqTime(reader, provider);
            FuzzUidTime(reader, provider);
        }
    }

private:
    void ExerciseSplitOnce()
    {
        CpuTimeReader reader;
        std::vector<std::string> splited;
        std::string colonLine = "1000:1 2 3 4";
        reader.Split(colonLine, ':', splited);
        splited.clear();
        std::string spaceLine = "  1  2 invalid 3  ";
        reader.Split(spaceLine, ' ', splited);
    }

    void FuzzActiveTime(CpuTimeReader& reader, FuzzedDataProvider& provider)
    {
        int32_t uid = std::max(provider.ConsumeIntegral<int32_t>(), MIN_UID);
        std::string firstLine = JoinNumbers(BuildNumbers(provider, ACTIVE_TIME_TOKEN_COUNT, BASE_TIME_VALUE));
        (void)reader.ReadUidCpuActiveTimeImpl(firstLine, uid);

        std::string secondLine = JoinNumbers(BuildNumbers(provider, ACTIVE_TIME_TOKEN_COUNT, ACTIVE_TIME_LARGE_BASE));
        (void)reader.ReadUidCpuActiveTimeImpl(secondLine, uid);
    }

    void FuzzClusterTime(CpuTimeReader& reader, FuzzedDataProvider& provider)
    {
        int32_t uid = std::max(provider.ConsumeIntegral<int32_t>(), MIN_UID);
        std::vector<uint16_t> clusters = BuildClusters(provider);
        std::vector<uint16_t> parsedClusters;
        std::string policyLine = BuildPolicyLine(clusters);
        reader.ReadPolicy(parsedClusters, policyLine);
        if (!parsedClusters.empty()) {
            clusters = parsedClusters;
        }

        size_t tokenCount = SumClusterCores(clusters);
        std::vector<int64_t> clusterTime;
        std::vector<int64_t> increments;
        std::string firstLine = JoinNumbers(BuildNumbers(provider, tokenCount, BASE_TIME_VALUE));
        (void)reader.ReadClusterTimeIncrement(clusterTime, increments, uid, clusters, firstLine);

        std::vector<int64_t> nextClusterTime;
        std::vector<int64_t> nextIncrements;
        std::string secondLine = JoinNumbers(BuildNumbers(provider, tokenCount, CLUSTER_TIME_LARGE_BASE));
        (void)reader.ReadClusterTimeIncrement(nextClusterTime, nextIncrements, uid, clusters, secondLine);

        if (!clusters.empty() && nextIncrements.size() == clusters.size()) {
            auto iter = reader.clusterTimeMap_.find(uid);
            if (iter == reader.clusterTimeMap_.end()) {
                reader.clusterTimeMap_.insert(std::make_pair(uid, std::vector<int64_t>(nextIncrements.size(), 0)));
            }
            auto clusterTimeIter = reader.clusterTimeMap_.find(uid);
            if (clusterTimeIter != reader.clusterTimeMap_.end() && clusterTimeIter->second.size() >= clusters.size()) {
                reader.AddIncrementsToClusterTime(clusterTimeIter->second, nextIncrements, clusters);
            }
        }
    }

    void FuzzFreqTime(CpuTimeReader& reader, FuzzedDataProvider& provider)
    {
        int32_t uid = std::max(provider.ConsumeIntegral<int32_t>(), MIN_UID);
        size_t tokenCount = GetParserFreqTokenCount(service_);
        std::vector<std::string> tokens = BuildFreqTokens(provider, tokenCount, BASE_TIME_VALUE);
        std::map<uint32_t, std::vector<int64_t>> speedTime;
        std::map<uint32_t, std::vector<int64_t>> increments;
        (void)reader.ReadFreqTimeIncrement(speedTime, increments, uid, tokens);

        if (!increments.empty()) {
            auto uidIncrements = increments;
            reader.wakelockCounts_ = provider.ConsumeIntegralInRange<uint32_t>(0, MAX_WAKELOCK_COUNT);
            reader.DistributeFreqTime(uidIncrements, increments);
            reader.AddFreqTimeToUid(uidIncrements, uid);
        }

        std::vector<std::string> nextTokens = BuildFreqTokens(provider, tokenCount, FREQ_TIME_LARGE_BASE);
        std::map<uint32_t, std::vector<int64_t>> nextSpeedTime;
        std::map<uint32_t, std::vector<int64_t>> nextIncrements;
        (void)reader.ReadFreqTimeIncrement(nextSpeedTime, nextIncrements, uid, nextTokens);

        if (!nextSpeedTime.empty()) {
            auto lastMap = nextSpeedTime;
            for (auto& item : lastMap) {
                for (auto& value : item.second) {
                    value = std::max<int64_t>(0, value - FREQ_TIME_DELTA);
                }
            }
            std::map<uint32_t, std::vector<int64_t>> processIncrements;
            uint32_t firstIndex = nextSpeedTime.begin()->first;
            (void)reader.ProcessFreqTime(lastMap, processIncrements, nextSpeedTime, firstIndex, uid);
        }
    }

    void FuzzUidTime(CpuTimeReader& reader, FuzzedDataProvider& provider)
    {
        int32_t uid = std::max(provider.ConsumeIntegral<int32_t>(), MIN_UID);
        std::vector<int64_t> cpuTime;
        std::vector<int64_t> uidIncrements;
        std::string firstLine = JoinNumbers(BuildNumbers(provider, UID_TIME_TOKEN_COUNT, BASE_TIME_VALUE));
        (void)reader.ReadUidTimeIncrement(cpuTime, uidIncrements, uid, firstLine);
        reader.UpdateUidTimeMap(uid, uidIncrements);

        std::vector<int64_t> nextCpuTime;
        std::vector<int64_t> nextUidIncrements;
        std::string secondLine = JoinNumbers(BuildNumbers(provider, UID_TIME_TOKEN_COUNT, UID_TIME_LARGE_BASE));
        reader.wakelockCounts_ = provider.ConsumeIntegralInRange<uint32_t>(0, MAX_WAKELOCK_COUNT);
        (void)reader.ReadUidTimeIncrement(nextCpuTime, nextUidIncrements, uid, secondLine);
        if (!nextUidIncrements.empty()) {
            reader.UpdateUidTimeMap(uid, nextUidIncrements);
        }
    }

    OHOS::sptr<BatteryStatsService> service_ = nullptr;
};

CpuTimeReaderInternalFuzzer* g_internalFuzzer = nullptr;
} // namespace

extern "C" int LLVMFuzzerInitialize(int* argc, char*** argv)
{
    (void)argc;
    (void)argv;
    static CpuTimeReaderInternalFuzzer fuzzer;
    g_internalFuzzer = &fuzzer;
    fuzzer.Initialize();
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    FuzzedDataProvider provider(data, size);
    g_internalFuzzer->Fuzz(provider);
    return 0;
}
