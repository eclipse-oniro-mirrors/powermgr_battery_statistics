# battery_statistics API清单

本模块全部对外API面的盘点。覆盖 3 类API面（A1 Inner API、A2 SA IPC、A5 NAPI/ArkTS 绑定）共 3 组对外契约，另含 1 组配置声明（A8）。

> 源码基线：`271a545acc0ececc746cfe0bb7c1501943df7c64`。每组的契约详情见 [API实体知识](battery_statistics-Api.md)；本页只回答"有什么、给谁用、多稳定"。

## API分类总览

| API类别 | 覆盖内容（目录/头文件） | 主要消费者 | 稳定性 | 详细条目 |
|---|---|---|---|---|
| Inner API（C++ inner_api） | `interfaces/inner_api/include/`（`battery_stats_client.h`、`battery_stats_info.h`、`battery_stats_errors.h`） | 系统服务/框架组件（C++） | 自由演进 | BatteryStatsClient 客户端 |
| SA IPC接口 | `services/IBatteryStats.idl`、`sa_profile/3304.json` | 跨进程调用方（client↔service） | IPC码冻结 | IBatteryStats SA IPC |
| NAPI / ArkTS（@ohos.batteryStatistics） | `frameworks/napi/`、`frameworks/ets/taihe/` | 系统应用（ArkTS） | API评审冻结 | @ohos.batteryStatistics ArkTS 绑定 |
| 配置声明格式 | `sa_profile/3304.json`、`services/profile/power_average.json`、`batterystats.yaml` | SA 注册/产品配置/DFX | 视格式定 | 配置声明 |

## 各API面明细

### 1. Inner API（C++ inner_api）

| 头文件 | 库（BUILD.gn目标） | 接口组/类 | 用途一句话 | 条目 |
|---|---|---|---|---|
| `interfaces/inner_api/include/battery_stats_client.h` | `batterystats_client`（`libbatterystats_client.so`） | `BatteryStatsClient` | 耗电统计查询客户端单例，IPC 转发至 SA 3304 | BatteryStatsClient 客户端 |
| `interfaces/inner_api/include/battery_stats_info.h` | 同上 | `BatteryStatsInfo`、`ParcelableBatteryStatsList` | 耗电统计结果数据结构与 Parcelable 序列化 | BatteryStatsClient 客户端 |
| `interfaces/inner_api/include/battery_stats_errors.h` | 同上 | `StatsError` | 对外错误码枚举（201/202/401/4600101） | BatteryStatsClient 客户端 |

说明：三头文件同属一个 inner_kits 声明（见 `bundle.json` 的 `inner_kits[0]`，`header_base` 为 `interfaces/inner_api/include`），导出符号边界由 `interfaces/inner_api/libbatterystats_client.map` 版本脚本界定（仅导出 `BatteryStatsClient`/`BatteryStatsProxy`/`BatteryStatsInfo`/`ParcelableBatteryStatsList` 的符号）。

### 2. SA IPC接口

| IDL文件 | SA ID | 服务端实现 | 客户端形态 | 条目 |
|---|---|---|---|---|
| `services/IBatteryStats.idl` | 3304（`POWER_MANAGER_BATT_STATS_SERVICE_ID`） | `services/native/src/battery_stats_service.cpp`（继承 IDL 生成的 `BatteryStatsStub`） | IDL 生成的 `BatteryStatsProxy`（`services/BUILD.gn` 目标 `batterystats_proxy`） | IBatteryStats SA IPC |

说明：IPC 码由 IDL 工具自动分配（首个方法显式 `[ipccode 0]`，其余自增），属 ABI 契约。`services/BUILD.gn` 通过 `idl_gen_interface("batterystats_interface")` 消费 `IBatteryStats.idl` 生成 `*_proxy.cpp`/`*_stub.cpp`（`batterystats_proxy`、`batterystats_stub` 两个 source_set）。

### 3. NAPI / ArkTS（@ohos.batteryStatistics）

| 实现路径 | Kit归属 | syscap | 开放级别 | 条目 |
|---|---|---|---|---|
| `frameworks/napi/`（模块名 `batteryStatistics`，产物 `libbatterystatistics.z.so`） | @ohos.batteryStatistics | `SystemCapability.PowerManager.BatteryStatistics` | 系统API | @ohos.batteryStatistics ArkTS 绑定 |
| `frameworks/ets/taihe/battery_stats/idl/ohos.batteryStatistics.taihe`（产物 `libbatterystats_taihe_native.z.so`） | @ohos.batteryStatistics | 同上 | 系统API | @ohos.batteryStatistics ArkTS 绑定 |

说明：d.ts 本体（`@ohos.batteryStatistics.d.ts`）在跨仓 `interface/sdk-js`，本仓只维护两套绑定实现（NAPI 与 Taihe/ANI），均向下复用 `batterystats_client` 内部 API。对外 5 个函数：`getBatteryStats`、`getAppPowerValue`、`getAppPowerPercent`、`getHardwareUnitPowerValue`、`getHardwareUnitPowerPercent`，外加 `ConsumptionType` 枚举。

### 4. 配置声明格式

| 格式 | 典型文件位置 | 声明对象 | 解析方 | 条目 |
|---|---|---|---|---|
| JSON（SA profile） | `sa_profile/3304.json` | SA 3304 注册（进程 `powermgr`、`run-on-create: false`、`libbatterystats_service.z.so`） | samgr/safwk | 配置声明 |
| JSON（平均耗电配置） | `services/profile/power_average.json` | 各硬件/软件耗电系数，产品可定制 | `services/native/src/battery_stats_parser.cpp`（`BatteryStatsParser`） | 配置声明 |
| YAML（HiSysEvent） | `batterystats.yaml` | domain `STATS` 下统计事件定义（`POWER_WORKSCHEDULER`、`POWER_SENSOR_GRAVITY`、`POWER_SENSOR_PROXIMITY`） | hiview/HiSysEvent | 配置声明 |

说明：`utils:batterystats_utils` 在 `bundle.json` 的 `inner_kits[1]` 中声明但 `header_files` 为空且 `visibility` 限定为 `thermal_manager`，属受限共享工具库（非对外头文件 kit），不单列 API 组，仅在此注明以闭合 inner_kits 覆盖核对。

## 消费者视图

| API面 | 已知主要消费方 | 跨仓同步点（如有） |
|---|---|---|
| Inner API（C++） | `frameworks/napi`、`frameworks/ets/taihe`（仓内绑定）；跨仓 `thermal_manager`（经 `utils:batterystats_utils` 受限可见） | 无独立 ID/IPC 码同步点；inner_api 头文件变更需同步两套绑定与版本脚本 |
| SA IPC | 本仓 client↔service；`batterystats_proxy` 同时链接进 client 与 napi/taihe 绑定 | SA ID `POWER_MANAGER_BATT_STATS_SERVICE_ID`（=3304）定义在跨仓 `system_ability_definition.h`，属跨仓同步点 |
| ArkTS（@ohos.batteryStatistics） | 系统应用（ArkTS） | d.ts 在跨仓 `interface/sdk-js`；syscap `SystemCapability.PowerManager.BatteryStatistics` 在 `bundle.json` 声明 |
| 配置声明 | samgr（SA profile）、产品团队（power_average.json）、hiview（yaml） | power_average.json schema 变更需产品团队评审 |

## 稳定性与变更边界

- **自由演进**：Inner API（C++）头文件与 `BatteryStatsClient` 方法签名无对外兼容承诺，可随版本变更，但须同步 `frameworks/napi`、`frameworks/ets/taihe` 两套绑定及 `interfaces/inner_api/libbatterystats_client.map` 版本脚本。
- **IPC码冻结**：`services/IBatteryStats.idl` 的 IPC 码为 ABI 契约——新增方法只能追加新码值，禁止删除、重排或复用已有码值；IDL 变更需同步生成 stub/proxy（由构建自动生成，勿手改生成物）。
- **API评审冻结**：`@ohos.batteryStatistics` 的 d.ts API（5 函数 + `ConsumptionType` 枚举）受系统API评审约束，签名/错误码/枚举值变更需走 API 评审，新增枚举值只追加。SA ID 3304 为跨仓 `system_ability_definition.h` 同步点，禁止改值。
