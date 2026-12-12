# battery_statistics API设计与变更约束

新增或修改本模块API前必读。本页是**API层面的模块铁律**；通用编码约束见 `AGENTS.md` 及 docs/knowledge/（存在，含 architecture/business-context/coding-standards/glossary/Entity/Technology）的编码约束文档，不重复。

> 源码基线：`271a545acc0ececc746cfe0bb7c1501943df7c64`。本页规则必须从当前代码/构建配置中核实得出；社区通用规范仅在与本仓实际一致时引用。

## 命名与风格

- 命名空间统一 `OHOS::PowerMgr`；客户端类 `BatteryStatsClient`、数据类 `BatteryStatsInfo`/`ParcelableBatteryStatsList`、错误枚举 `StatsError`、服务端类 `BatteryStatsService`/`BatteryStatsCore`、IPC 接口 `IBatteryStats`。库目标名 `batterystats_client`/`batterystats_service`/`batterystatistics`，产物 `libbatterystats_client.so`/`libbatterystats_service.z.so`/`libbatterystatistics.z.so`。
- IDL 方法命名以 `Ipc` 后缀收尾（如 `GetAppStatsMahIpc`），与客户端公共方法（`GetAppStatsMah`，无后缀）区分；公共方法名同时作为客户端对外承诺名。
- ArkTS 对外名采用业务语义而非内部名：`getAppPowerValue`（对应 `GetAppStatsMah`）、`getHardwareUnitPowerValue`（对应 `GetPartStatsMah`）；新增 ArkTS 函数须遵循此命名风格并同步 NAPI（`frameworks/napi/`）与 Taihe（`frameworks/ets/taihe/battery_stats/idl/ohos.batteryStatistics.taihe`）两套绑定。
- 头文件放置：对外 C++ API 只放 `interfaces/inner_api/include/`；内部头放 `services/native/include/`、`utils/native/include/`、`frameworks/napi/include/`。inner_api 头文件变更须同步 `interfaces/inner_api/libbatterystats_client.map` 版本脚本的导出符号。

## 错误码

- 对外错误码定义在 `interfaces/inner_api/include/battery_stats_errors.h` 的 `enum class StatsError`：`ERR_OK=0`、`ERR_PERMISSION_DENIED=201`、`ERR_SYSTEM_API_DENIED=202`、`ERR_PARAM_INVALID=401`、`ERR_CONNECTION_FAIL=4600101`。这四个非零码与 ArkTS d.ts 错误码对齐（201/202/401 为系统API通用码，4600101 为本模块业务码）。
- 服务端内部错误码定义在 `utils/native/include/stats_errors.h`，经 `ErrCodeOffset(SUBSYS_POWERMNG, STATS_MODULE_TYPE_SERVICE)` 偏移生成 `E_STATS_*`（写/读 Parcel 失败、取 samgr 失败、取服务失败、加死亡通知失败、内部错误、参数超限等），仅服务端内部使用，不对外暴露。
- 新增错误码规则：对外 `StatsError` 只追加不复用已有值，且须同步 NAPI/Taihe 错误表（`frameworks/napi/src/napi_error.cpp` 与 `frameworks/ets/taihe/battery_stats/src/ohos.batteryStatistics.impl.cpp` 同表）；内部 `E_STATS_*` 在 enum 末尾追加。
- 关键区分：201=权限拒绝（`Permission::IsSystem` 否）、202=非系统API、401=参数非法（NAPI argc/类型校验）、4600101=SA 连接失败（`Connect()` 取代理失败）。

## 权限与安全

- 本模块采用**系统身份校验**而非 `ohos.permission.*` 字符串权限：服务端公共方法入口调 `Permission::IsSystem()`（来自 `power_manager:power_permission`，`services/BUILD.gn` 的 `external_deps`），非系统调用置 `ERR_SYSTEM_API_DENIED`(202) 并返回默认值。`Dump`/`ShellDump` 同样校验。
- ArkTS API 为系统API（d.ts 标注 systemapi），非系统应用在 JS 引擎层即被拒；服务端 `Permission::IsSystem()` 为兜底。
- 新增 API 的权限要求：若仍为系统API，须在 d.ts 标 systemapi 并保证服务端入口有 `Permission::IsSystem()` 校验；不引入新的 `ohos.permission.*` 字符串权限（本模块无此先例，需评审方可引入）。
- 敏感信息约束：`Dump` 文本可含 uid/耗电值，按 `sa_profile/3304.json` 的 `dump_level: 1` 输出；日志中 uid/statsType 用 `%{public}` ，deviceId 用 `%{private}`（见 `services/native/src/battery_stats_service.cpp`）。

## 兼容性与版本

- **IPC与序列化**：`services/IBatteryStats.idl` 的 IPC 码为 ABI 契约——IDL 工具按方法顺序自动分配（首方法显式 `[ipccode 0]`，其余自增），禁止删除、重排或复用已有方法/码值；新增方法只能在 IDL 末尾追加。stub/proxy 由 `idl_gen_interface` 生成（`services/BUILD.gn`），**禁止手改生成物**（`*_proxy.cpp`/`*_stub.cpp`/`*_ipc_interface_code.h` 在 `${target_gen_dir}`）。`ParcelableBatteryStatsList` 序列化结构变更属破坏性变更，须两侧同步。
- **枚举与ID**：`BatteryStatsInfo::ConsumptionType`（值从 -17 起）与 `StatsUtils::StatsType`（值从 -1 起）为对外/跨层枚举，新增值只追加不改既有值；SA ID `POWER_MANAGER_BATT_STATS_SERVICE_ID`(=3304) 定义在跨仓 `system_ability_definition.h`，禁止改值，属跨仓同步点。
- **版本脚本**：`interfaces/inner_api/libbatterystats_client.map` 界定 `libbatterystats_client.so` 导出符号（`BatteryStatsClient`/`BatteryStatsProxy`/`BatteryStatsInfo`/`ParcelableBatteryStatsList`），修改已有符号可见性属破坏性变更。
- **HDI版本化**：不适用（本仓 `min_hdi_proxy_version: []`，无 HDI 依赖）。
- **NDK/公共API**：d.ts 在跨仓 `interface/sdk-js`，本仓只维护 NAPI/Taihe 绑定；d.ts 签名/错误码/枚举值变更须走系统API评审，`@since` 标注与废弃流程按 sdk 仓规范。

## syscap与产品适配

- syscap 声明：`bundle.json` 声明 `SystemCapability.PowerManager.BatteryStatistics`，`adapted_system_type` 仅 `standard`。新增 ArkTS API 须评估是否需新增 syscap 或在既有 syscap 下演进。
- 特性开关：`batterystats.gni` 通过 `global_parts_info` 做 part 检测（`HAS_BATTERYSTATS_BLUETOOTH_PART`/`WIFI_PART`/`DISPLAY_MANAGER_PART`/`CALL_MANAGER_PART`/`CONFIG_POLICY_PART`），决定是否编译对应子系统订阅与外部依赖。part 检测变更须同步 `bundle.json` 的 `deps.components`。
- 产品配置：`services/profile/power_average.json` 为平均耗电系数配置，不同产品可定制；schema 变更须向后兼容（新增字段可被旧版本忽略），并经产品团队评审。

## DFX要求

- HiSysEvent：事件定义在 `batterystats.yaml`（domain `STATS`），现有 `POWER_WORKSCHEDULER`/`POWER_SENSOR_GRAVITY`/`POWER_SENSOR_PROXIMITY`；新增统计事件须在此 yaml 声明并经 DFX 团队评审。服务端经 `BatteryStatsListener` 订阅 hiview 的 `PowerStats`/`DISTSCHEDULE` tag 事件（`AddHiSysEventListener`）。
- HiLog：domain `0xD002961`（`utils/native/include/stats_log.h` 的 `DOMAIN_SERVICE`），tag `StatsSvc`/`StatsFwk`/`StatsUtils`；IDL 生成代码日志配置 `log_domainid = "0xD002962"`、`log_tag = "StatsSvc"`（`services/BUILD.gn`）。新增日志沿用 `STATS_HILOG*` 宏。
- HiCollie：每个 `*Ipc` 入口包裹 `StatsXCollie`（`utils/native/include/stats_xcollie.h`）做超时守护；新增 IPC 方法须加 `StatsXCollie`。
- dump 支持：`BatteryStatsService::Dump`（hidumper 入口）+ `BatteryStatsDumper::Dump`，`sa_profile/3304.json` 的 `dump_level: 1`。

## 变更检查清单

### 新增API

- [ ] 声明位置符合"命名与风格"规则；对外错误码已在 `battery_stats_errors.h` 追加并同步 NAPI/Taihe 错误表
- [ ] 权限（systemapi + `Permission::IsSystem()`）/syscap/适配范围（standard）已评估并声明
- [ ] IPC 同步点：IDL 末尾追加方法（新码值自增）；生成 stub/proxy；版本脚本 `libbatterystats_client.map` 同步新导出符号
- [ ] 枚举同步点：`ConsumptionType`/`StatsType` 仅追加值，NAPI `CreateEnumStatsType` 与 Taihe IDL 同步
- [ ] 单测/fuzz 已新增（标注测试目标名，参考 `test/unittest/` 与 `test/fuzztest/`，新增 IPC 接口须配套 fuzzer）
- [ ] [api-inventory.md] 与 [battery_statistics-Api.md] 已同步新条目

### 修改API

- [ ] 签名/语义/返回值变化的影响域已核对（消费者视图：`frameworks/napi`、`frameworks/ets/taihe`、跨仓 `thermal_manager`）
- [ ] 兼容性评估完成（IPC 码/序列化结构/枚举值/版本脚本符号属破坏性变更，须有明确不兼容说明或评审结论）
- [ ] IDL 变更的生成 stub/proxy 已由构建重生成（勿手改）；两套绑定（NAPI/Taihe）已同步
- [ ] 相关知识条目已更新到新语义

### 删除/废弃API

- [ ] 消费方已确认（无消费或已迁移）；d.ts deprecated 标注与替代说明已给出
- [ ] IDL 方法删除属破坏性变更（IPC 码不可复用），须走版本评审；[api-inventory.md] 稳定性边界声明未违反
