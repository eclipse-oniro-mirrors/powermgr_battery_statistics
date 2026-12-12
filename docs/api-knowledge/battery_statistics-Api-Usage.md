# battery_statistics API场景用法

面向SDD需求开发的场景知识：**需求场景 → API组合 → 用法骨架 → 约束检查点**。每节回答"要做X需求，用哪些API、怎么组合、坑在哪"。场景选取标准：SDD需求开发中反复出现的调用模式（系统组件查询耗电、ArkTS 系统应用查询、dump 诊断）。

> 源码基线：`271a545acc0ececc746cfe0bb7c1501943df7c64`。单API契约见 [API实体知识](battery_statistics-Api.md)；新增API规范见 [api-conventions.md](api-conventions.md)。

## 场景：作为 C++ 系统组件查询应用与硬件耗电统计

| 子维度 | 内容 |
|---|---|
| 需求描述 | 系统服务/框架需读取当前耗电快照：某应用耗电量(mAh/百分比)、某硬件(屏幕/WiFi/CPU等)耗电量、某类统计总时长/总流量。设计时先确定三件事：调用方身份（须系统进程）、同步/异步边界（全同步 IPC）、是否需要重置快照 |
| 涉及API | [BatteryStatsClient 客户端]：`GetAppStatsMah`/`GetAppStatsPercent`/`GetPartStatsMah`/`GetPartStatsPercent`/`GetTotalTimeSecond`/`GetTotalDataBytes`/`GetBatteryStats`/`GetLastError` |
| 用法骨架 | 见下方代码块，对照 `test/unittest/src/clienttest/stats_powermgr_test.cpp` |
| 约束检查点 | 1) 调用方须系统身份，否则 `GetLastError()` 返回 202；2) 所有查询返回值非异常标记——须主动调 `GetLastError()` 探测业务错误（IPC 始终受理成功）；3) uid 须有效应用 uid，`ConsumptionType`/`StatsType` 须有效枚举；4) 首次调用触发 SA 3304 懒启动，连接失败返 4600101；5) `GetLastError()` 一次性，读取后清零 |
| 常见错误 | 表现：拿到 0 值却以为无耗电 → 根因：权限被拒(202)时服务端返回 `DEFAULT_VALUE=0`，未查 `GetLastError` → 正确做法：每次查询后判 `GetLastError()==ERR_OK` 再用结果 |

```cpp
#include "battery_stats_client.h"
#include "battery_stats_info.h"
using namespace OHOS::PowerMgr;

auto& client = BatteryStatsClient::GetInstance();
// 应用耗电（mAh 与百分比）
double mah = client.GetAppStatsMah(uid);
double pct = client.GetAppStatsPercent(uid);
if (client.GetLastError() != StatsError::ERR_OK) { /* 处理 202/4600101 等 */ }

// 硬件耗电（按 ConsumptionType）
double screenMah = client.GetPartStatsMah(BatteryStatsInfo::CONSUMPTION_TYPE_SCREEN);
double screenPct = client.GetPartStatsPercent(BatteryStatsInfo::CONSUMPTION_TYPE_SCREEN);

// 总时长（秒）与总流量（字节），uid 可省略取全局
uint64_t sec = client.GetTotalTimeSecond(StatsUtils::STATS_TYPE_SCREEN_ON);
uint64_t bytes = client.GetTotalDataBytes(StatsUtils::STATS_TYPE_WIFI_SCAN, uid);

// 取全部快照
BatteryStatsInfoList list = client.GetBatteryStats();
```

## 场景：作为 ArkTS 系统应用查询耗电

| 子维度 | 内容 |
|---|---|
| 需求描述 | 系统应用（ArkTS）需在设置/耗电排行等界面展示耗电。先确定：调用方须系统应用（d.ts systemapi）、`getBatteryStats` 异步(Promise/Callback)、其余四函数同步 |
| 涉及API | [@ohos.batteryStatistics ArkTS 绑定]：`getBatteryStats`、`getAppPowerValue`、`getAppPowerPercent`、`getHardwareUnitPowerValue`、`getHardwareUnitPowerPercent`、`ConsumptionType` |
| 用法骨架 | 见下方代码块，NAPI 注册见 `frameworks/napi/src/battery_stats_module.cpp` |
| 约束检查点 | 1) 须系统应用，否则 JS 引擎层抛 202；2) `getBatteryStats` 无参或传 1 个 Callback，argc>1 抛 401；3) `getHardwareUnitPowerValue` 的 type 须为合法 `ConsumptionType`，非法抛 401；4) 同步函数返回 0 未必无耗电，可能服务连接失败(4600101)；5) syscap `SystemCapability.PowerManager.BatteryStatistics` 须已适配 |
| 常见错误 | 表现：`getAppPowerValue` 抛 401 → 根因：传了非 number 的 uid 或多传参数 → 正确做法：严格 `getAppPowerValue(uid: number)` 单参 |

```ts
import batteryStatistics from '@ohos.batteryStatistics';

// 应用耗电（同步）
const mah: number = batteryStatistics.getAppPowerValue(uid);
const pct: number = batteryStatistics.getAppPowerPercent(uid);

// 硬件耗电（同步，按 ConsumptionType 枚举）
const screenMah: number =
    batteryStatistics.getHardwareUnitPowerValue(batteryStatistics.ConsumptionType.CONSUMPTION_TYPE_SCREEN);

// 全部快照（异步 Promise）
batteryStatistics.getBatteryStats().then((list: Array<batteryStatistics.BatteryStatsInfo>) => {
    // list[i].uid / .type / .power
});
```

## 场景：通过 hidumper 导出耗电快照与错误诊断

| 子维度 | 内容 |
|---|---|
| 需求描述 | 调试/DFX 需导出耗电统计文本快照，或在 C++ 侧诊断"为何查询无数据"。先确定：dump 调用方须系统身份、须 `isBootCompleted_`、参数个数 `<10` |
| 涉及API | [BatteryStatsClient 客户端]：`Dump`、`GetLastError`；服务端 `BatteryStatsService::Dump`/`ShellDump`（经 `BatteryStatsDumper::Dump`） |
| 用法骨架 | 见下方代码块，对照 `test/unittest/src/clienttest/stats_dump_test.cpp` |
| 约束检查点 | 1) 非系统身份 `Dump` 返回权限拒绝；2) `argc >= 10` 客户端直接返 `"remote error"` 不下发；3) 未开机完成服务端 `Dump` 返 `ERR_NO_INIT`；4) `ShellDump` 非系统或未 boot 返空串；5) hidumper 命令须经 `BatteryStatsDumper::Dump` 解析子命令 |
| 常见错误 | 表现：dump 返回空 → 根因：`isBootCompleted_` 未置 true 或非系统调用 → 正确做法：确认 boot 完成、以系统身份调用 |

```cpp
#include "battery_stats_client.h"
using namespace OHOS::PowerMgr;

auto& client = BatteryStatsClient::GetInstance();
std::vector<std::string> args = {"--help"};
std::string result = client.Dump(args);   // argc < 10 才下发到服务端
// result 为文本快照；连接失败返 "can't connect service"，服务端错误返 "remote error"
```
