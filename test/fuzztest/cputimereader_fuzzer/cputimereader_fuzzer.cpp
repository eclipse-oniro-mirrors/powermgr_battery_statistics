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

#include "cputimereader_fuzzer.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "cpu_time_reader.h"

#include "battery_stats_service.h"
#include "stats_helper.h"

using namespace OHOS::PowerMgr;

namespace {
constexpr size_t MIN_FUZZ_SIZE = 1;
constexpr int32_t DEFAULT_UID = 1000;
constexpr uint8_t MAX_TOKEN_VALUE = 100;
constexpr uint8_t MAX_CLUSTER_COUNT = 2;
constexpr uint8_t MAX_CLUSTER_CORE_COUNT = 2;
constexpr uint8_t TOKEN_COUNT = 64;
constexpr int64_t ACTIVE_TIME_TOKEN_COUNT = 4;
constexpr int64_t UID_TIME_TOKEN_COUNT = 2;
constexpr uint32_t WAKELOCK_COUNT_MOD_BASE = 2;
constexpr int64_t FREQ_TIME_DELTA = 10;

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

int64_t MakeSmallNumber(const uint8_t* data, size_t size, size_t& offset, int64_t fallback)
{
    if (data == nullptr || size == 0) {
        return fallback;
    }
    uint8_t raw = data[offset % size];
    offset++;
    return static_cast<int64_t>(raw % MAX_TOKEN_VALUE);
}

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

std::vector<int64_t> BuildNumbers(const uint8_t* data, size_t size, size_t& offset, size_t count, int64_t base)
{
    std::vector<int64_t> values;
    values.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        values.push_back(base + MakeSmallNumber(data, size, offset, static_cast<int64_t>(i + 1)));
    }
    return values;
}

std::vector<uint16_t> BuildClusters(const uint8_t* data, size_t size, size_t& offset)
{
    uint16_t clusterCount = static_cast<uint16_t>((MakeSmallNumber(data, size, offset, 1) % MAX_CLUSTER_COUNT) + 1);
    std::vector<uint16_t> clusters;
    clusters.reserve(clusterCount);
    for (uint16_t i = 0; i < clusterCount; ++i) {
        clusters.push_back(static_cast<uint16_t>((MakeSmallNumber(data, size, offset, 1) %
            MAX_CLUSTER_CORE_COUNT) + 1));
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

std::vector<std::string> BuildFreqTokens(const uint8_t* data, size_t size, size_t& offset, size_t count, int64_t base)
{
    std::vector<std::string> tokens;
    tokens.reserve(count);
    for (size_t i = 0; i < count; ++i) {
        tokens.push_back(std::to_string(base + MakeSmallNumber(data, size, offset, static_cast<int64_t>(i + 1))));
    }
    return tokens;
}

size_t GetParserFreqTokenCount(const OHOS::sptr<BatteryStatsService>& service)
{
    if (service == nullptr || service->GetBatteryStatsParser() == nullptr) {
        return TOKEN_COUNT;
    }
    size_t count = 0;
    auto parser = service->GetBatteryStatsParser();
    for (uint16_t cluster = 0; cluster < parser->GetClusterNum(); ++cluster) {
        count += parser->GetSpeedNum(cluster);
    }
    return std::max<size_t>(count, 1);
}

class CpuTimeReaderFuzzer {
public:
    CpuTimeReaderFuzzer()
    {
        service_ = BatteryStatsService::GetInstance();
        if (service_ != nullptr) {
            service_->OnStart();
        }
    }

    ~CpuTimeReaderFuzzer()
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
        int32_t uid = ReadValue<int32_t>(data, size, offset, DEFAULT_UID);
        uid = std::max(uid, 0);
        StatsHelper::SetOnBattery((data[0] & 0x01) != 0);

        CpuTimeReader reader;
        FuzzPublicApi(reader, uid);
        FuzzSplit(reader);
        FuzzActiveTime(reader, data, size, offset, uid);
        FuzzClusterTime(reader, data, size, offset, uid);
        FuzzFreqTime(reader, data, size, offset, uid);
        FuzzUidTime(reader, data, size, offset, uid);
        FuzzDump(reader, uid);
    }

private:
    void FuzzPublicApi(CpuTimeReader& reader, int32_t uid)
    {
        reader.Init();
        reader.UpdateCpuTime();
        reader.ReadUidCpuActiveTime();
        reader.ReadUidCpuClusterTime();
        reader.ReadUidCpuFreqTime();
        reader.ReadUidCpuTime();
        reader.GetUidCpuActiveTimeMs(uid);
        reader.GetUidCpuClusterTimeMs(uid, 0);
        reader.GetUidCpuClusterTimeMs(uid, 1);
        reader.GetUidCpuFreqTimeMs(uid, 0, 0);
        reader.GetUidCpuFreqTimeMs(uid, 1, 1);
        (void)reader.GetUidCpuTimeMs(uid);
    }

    void FuzzSplit(CpuTimeReader& reader)
    {
        std::vector<std::string> splited;
        std::string colonLine = "1000:1 2 3 4";
        reader.Split(colonLine, ':', splited);
        splited.clear();
        std::string spaceLine = "  1  2 invalid 3  ";
        reader.Split(spaceLine, ' ', splited);
    }

    void FuzzActiveTime(CpuTimeReader& reader, const uint8_t* data, size_t size, size_t& offset, int32_t uid)
    {
        std::string activeLine = JoinNumbers(BuildNumbers(data, size, offset, ACTIVE_TIME_TOKEN_COUNT, 1));
        reader.ReadUidCpuActiveTimeImpl(activeLine, uid);
        reader.GetUidCpuActiveTimeMs(uid);

        std::string largerLine = JoinNumbers(BuildNumbers(data, size, offset, ACTIVE_TIME_TOKEN_COUNT, 50));
        reader.ReadUidCpuActiveTimeImpl(largerLine, uid);
        reader.GetUidCpuActiveTimeMs(uid);

        std::string smallerLine = "0 0 0 0";
        reader.ReadUidCpuActiveTimeImpl(smallerLine, uid);
    }

    void FuzzClusterTime(CpuTimeReader& reader, const uint8_t* data, size_t size, size_t& offset, int32_t uid)
    {
        auto clusters = BuildClusters(data, size, offset);
        std::string policyLine = BuildPolicyLine(clusters);
        std::vector<uint16_t> parsedClusters;
        reader.ReadPolicy(parsedClusters, policyLine);
        if (!parsedClusters.empty()) {
            clusters = parsedClusters;
        }

        size_t tokenCount = 0;
        for (auto cluster : clusters) {
            tokenCount += cluster;
        }
        std::vector<int64_t> clusterTime;
        std::vector<int64_t> increments;
        std::string timeLine = JoinNumbers(BuildNumbers(data, size, offset, tokenCount, 1));
        reader.ReadClusterTimeIncrement(clusterTime, increments, uid, clusters, timeLine);

        std::vector<int64_t> largerClusterTime;
        std::vector<int64_t> largerIncrements;
        std::string largerLine = JoinNumbers(BuildNumbers(data, size, offset, tokenCount, 60));
        reader.ReadClusterTimeIncrement(largerClusterTime, largerIncrements, uid, clusters, largerLine);

        if (!largerIncrements.empty()) {
            if (reader.clusterTimeMap_.find(uid) == reader.clusterTimeMap_.end()) {
                reader.clusterTimeMap_.insert({uid, std::vector<int64_t>(largerIncrements.size(), 0)});
            }
            reader.AddIncrementsToClusterTime(reader.clusterTimeMap_[uid], largerIncrements, clusters);
        }
        reader.GetUidCpuClusterTimeMs(uid, 0);
        reader.GetUidCpuClusterTimeMs(uid, static_cast<uint32_t>(clusters.size()));
    }

    void FuzzFreqTime(CpuTimeReader& reader, const uint8_t* data, size_t size, size_t& offset, int32_t uid)
    {
        size_t tokenCount = GetParserFreqTokenCount(service_);
        auto tokens = BuildFreqTokens(data, size, offset, tokenCount, 1);
        std::map<uint32_t, std::vector<int64_t>> speedTime;
        std::map<uint32_t, std::vector<int64_t>> increments;
        reader.ReadFreqTimeIncrement(speedTime, increments, uid, tokens);

        if (!increments.empty()) {
            auto uidIncrements = increments;
            reader.wakelockCounts_ = static_cast<uint32_t>((offset % WAKELOCK_COUNT_MOD_BASE) + 1);
            reader.DistributeFreqTime(uidIncrements, increments);
            reader.AddFreqTimeToUid(uidIncrements, uid);
            reader.AddFreqTimeToUid(uidIncrements, uid);
        }

        auto largerTokens = BuildFreqTokens(data, size, offset, tokenCount, 70);
        std::map<uint32_t, std::vector<int64_t>> largerSpeedTime;
        std::map<uint32_t, std::vector<int64_t>> largerIncrements;
        reader.ReadFreqTimeIncrement(largerSpeedTime, largerIncrements, uid, largerTokens);

        if (!largerSpeedTime.empty()) {
            auto lastMap = largerSpeedTime;
            for (auto& item : lastMap) {
                for (auto& value : item.second) {
                    value = std::max<int64_t>(0, value - FREQ_TIME_DELTA);
                }
            }
            std::map<uint32_t, std::vector<int64_t>> processIncrements;
            reader.ProcessFreqTime(lastMap, processIncrements, largerSpeedTime, largerSpeedTime.begin()->first, uid);
        }
        reader.GetUidCpuFreqTimeMs(uid, 0, 0);
        reader.GetUidCpuFreqTimeMs(uid, 1, 1);
    }

    void FuzzUidTime(CpuTimeReader& reader, const uint8_t* data, size_t size, size_t& offset, int32_t uid)
    {
        std::vector<int64_t> cpuTime;
        std::vector<int64_t> uidIncrements;
        std::string timeLine = JoinNumbers(BuildNumbers(data, size, offset, UID_TIME_TOKEN_COUNT, 1));
        reader.ReadUidTimeIncrement(cpuTime, uidIncrements, uid, timeLine);
        reader.UpdateUidTimeMap(uid, uidIncrements);

        std::vector<int64_t> largerCpuTime;
        std::vector<int64_t> largerUidIncrements;
        std::string largerLine = JoinNumbers(BuildNumbers(data, size, offset, UID_TIME_TOKEN_COUNT, 80));
        reader.wakelockCounts_ = static_cast<uint32_t>((offset % WAKELOCK_COUNT_MOD_BASE) + 1);
        reader.ReadUidTimeIncrement(largerCpuTime, largerUidIncrements, uid, largerLine);
        reader.UpdateUidTimeMap(uid, largerUidIncrements);
        (void)reader.GetUidCpuTimeMs(uid);
    }

    void FuzzDump(CpuTimeReader& reader, int32_t uid)
    {
        std::string result;
        reader.DumpInfo(result, uid);
        reader.DumpInfo(result, uid == INT32_MAX ? uid : uid + 1);
    }

    OHOS::sptr<BatteryStatsService> service_ = nullptr;
};

CpuTimeReaderFuzzer g_fuzzer;
} // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    g_fuzzer.Fuzz(data, size);
    return 0;
}

