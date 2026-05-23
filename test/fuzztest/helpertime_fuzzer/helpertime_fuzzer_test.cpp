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

#define FUZZ_PROJECT_NAME "helpertime_fuzzer"

#include "stats_helper.h"
#include "stats_utils.h"
#include <cstdint>
#include <cstddef>
#include <memory>

using namespace OHOS::PowerMgr;

namespace {
constexpr size_t MIN_HELPER_DATA_SIZE = 8;
constexpr size_t INT64_BYTES = sizeof(int64_t);
constexpr uint8_t OPERATION_COUNT = 8;
constexpr uint8_t BATTERY_STATE_MASK = 0x01;
constexpr size_t MIN_STATIC_DATA_SIZE = 2;
constexpr uint8_t TIMER_OPERATION_MOD = 3;
constexpr size_t DATA_INDEX_FIRST = 0;
constexpr size_t DATA_INDEX_SECOND = 1;
constexpr uint8_t OP_START = 0;
constexpr uint8_t OP_STOP = 1;
constexpr uint8_t OP_GET_TIME = 2;
constexpr uint8_t OP_ADD_TIME = 3;
constexpr uint8_t OP_RESET = 4;
constexpr uint8_t OP_START_GET_STOP = 5;
constexpr uint8_t OP_DOUBLE_START_STOP = 6;
constexpr uint8_t OP_RESET_START_RESET = 7;
constexpr size_t INITIAL_OFFSET = 0;
constexpr size_t LOOP_START_INDEX = 0;
constexpr int FUZZER_SUCCESS = 0;

void TestActiveTimerOperations(const uint8_t* data, size_t size)
{
    auto timer = std::make_shared<StatsHelper::ActiveTimer>();
    size_t offset = INITIAL_OFFSET;

    while (offset < size) {
        uint8_t operation = data[offset++] % OPERATION_COUNT;

        switch (operation) {
            case OP_START:
                timer->StartRunning();
                break;
            case OP_STOP:
                timer->StopRunning();
                break;
            case OP_GET_TIME:
                timer->GetRunningTimeMs();
                break;
            case OP_ADD_TIME:
                if (offset + INT64_BYTES <= size) {
                    int64_t activeTime = *reinterpret_cast<const int64_t*>(&data[offset]);
                    offset += INT64_BYTES;
                    timer->AddRunningTimeMs(activeTime);
                }
                break;
            case OP_RESET:
                timer->Reset();
                break;
            case OP_START_GET_STOP:
                timer->StartRunning();
                timer->GetRunningTimeMs();
                timer->StopRunning();
                break;
            case OP_DOUBLE_START_STOP:
                timer->StartRunning();
                timer->StartRunning();
                timer->StopRunning();
                timer->StopRunning();
                break;
            case OP_RESET_START_RESET:
                timer->Reset();
                timer->StartRunning();
                timer->GetRunningTimeMs();
                timer->Reset();
                break;
            default:
                break;
        }
    }
}

void TestCounterOperations(const uint8_t* data, size_t size)
{
    auto counter = std::make_shared<StatsHelper::Counter>();
    size_t offset = INITIAL_OFFSET;

    while (offset + INT64_BYTES <= size) {
        int64_t count = *reinterpret_cast<const int64_t*>(&data[offset]);
        offset += INT64_BYTES;

        counter->AddCount(count);
        counter->GetCount();

        if (offset < size && (data[offset++] & BATTERY_STATE_MASK) != 0) {
            counter->Reset();
        }
    }

    counter->GetCount();
    counter->Reset();
    counter->GetCount();
}

void TestStaticHelperMethods(const uint8_t* data, size_t size)
{
    if (size < MIN_STATIC_DATA_SIZE) {
        return;
    }

    bool onBattery = (data[DATA_INDEX_FIRST] & BATTERY_STATE_MASK) != 0;
    bool screenOff = (data[DATA_INDEX_SECOND] & BATTERY_STATE_MASK) != 0;

    StatsHelper::SetOnBattery(onBattery);
    StatsHelper::SetScreenOff(screenOff);

    StatsHelper::IsOnBattery();
    StatsHelper::IsOnBatteryScreenOff();
    StatsHelper::GetOnBatteryBootTimeMs();
    StatsHelper::GetOnBatteryUpTimeMs();
    StatsHelper::GetBootTimeMs();
    StatsHelper::GetUpTimeMs();

    StatsHelper::SetOnBattery(!onBattery);
    StatsHelper::SetScreenOff(!screenOff);

    StatsHelper::IsOnBattery();
    StatsHelper::IsOnBatteryScreenOff();
}

void TestMultipleTimersAndCounters(const uint8_t* data, size_t size)
{
    constexpr size_t MAX_TIMERS = 5;
    constexpr size_t MAX_COUNTERS = 5;

    std::vector<std::shared_ptr<StatsHelper::ActiveTimer>> timers;
    std::vector<std::shared_ptr<StatsHelper::Counter>> counters;

    for (size_t i = LOOP_START_INDEX; i < MAX_TIMERS; i++) {
        timers.push_back(std::make_shared<StatsHelper::ActiveTimer>());
    }

    for (size_t i = LOOP_START_INDEX; i < MAX_COUNTERS; i++) {
        counters.push_back(std::make_shared<StatsHelper::Counter>());
    }

    size_t offset = INITIAL_OFFSET;
    while (offset < size) {
        uint8_t timerIdx = data[offset++] % MAX_TIMERS;
        if (offset < size) {
            uint8_t op = data[offset++] % TIMER_OPERATION_MOD;
            if (op == OP_START) {
                timers[timerIdx]->StartRunning();
            } else if (op == OP_STOP) {
                timers[timerIdx]->StopRunning();
            } else {
                timers[timerIdx]->GetRunningTimeMs();
            }
        }

        if (offset < size) {
            uint8_t counterIdx = data[offset++] % MAX_COUNTERS;
            if (offset + INT64_BYTES <= size) {
                int64_t count = *reinterpret_cast<const int64_t*>(&data[offset]);
                offset += INT64_BYTES;
                counters[counterIdx]->AddCount(count);
            }
        }
    }

    for (auto& timer : timers) {
        timer->GetRunningTimeMs();
        timer->Reset();
    }

    for (auto& counter : counters) {
        counter->GetCount();
        counter->Reset();
    }
}
}

/* Fuzzer entry point */
extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    if (data == nullptr || size < MIN_HELPER_DATA_SIZE) {
        return FUZZER_SUCCESS;
    }

    TestActiveTimerOperations(data, size);
    TestCounterOperations(data, size);
    TestStaticHelperMethods(data, size);
    TestMultipleTimersAndCounters(data, size);

    return FUZZER_SUCCESS;
}
