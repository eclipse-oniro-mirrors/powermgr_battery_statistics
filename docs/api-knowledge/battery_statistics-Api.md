# battery_statistics API实体知识

按API组组织，每组一张五维表：**接口定义、语义与场景、规格与约束、知识关联、代码与符号**。路径相对仓根；涉及的运行机制细节见兄弟目录 docs/knowledge/（存在，含 architecture/business-context/coding-standards/glossary/Entity/Technology；架构与术语见该目录），本页聚焦"对外契约"。

> 源码基线：`271a545acc0ececc746cfe0bb7c1501943df7c64`。API分组与总览见 [api-inventory.md](api-inventory.md)；只摘录本模块**对外承诺**的方法，内部辅助函数不入本页。

## BatteryStatsClient 客户端（BatteryStatsClient / BatteryStatsInfo / StatsError）

### 接口定义

| 子维度 | 内容 |
|---|---|
| 头文件与目标库 | `interfaces/inner_api/include/battery_stats_client.h`（`batterystats_client`，即 `libbatterystats_client.so`）；配套 `battery_stats_info.h`、`battery_stats_errors.h` |
| 关键方法 | `BatteryStatsInfoList GetBatteryStats()` — 取全部耗电统计快照；`double GetAppStatsMah(const int32_t& uid)` — 按应用 uid 取耗电毫安数；`double GetAppStatsPercent(const int32_t& uid)` — 按应用取耗电百分比；`double GetPartStatsMah(const BatteryStatsInfo::ConsumptionType& type)` — 按硬件类型取耗电毫安数；`double GetPartStatsPercent(const BatteryStatsInfo::ConsumptionType& type)` — 按硬件类型取百分比；`uint64_t GetTotalTimeSecond(const StatsUtils::StatsType&, const int32_t& uid=INVALID_VALUE)` — 取某类统计的总时长（秒）；`uint64_t GetTotalDataBytes(const StatsUtils::StatsType&, const int32_t& uid=INVALID_VALUE)` — 取总流量（字节）；`void SetOnBattery(bool)` — 设置电池供电态；`void Reset()` — 重置统计快照；`std::string Dump(const std::vector<std::string>&)` — hidumper 文本导出；`StatsError GetLastError()` — 取并清除最近业务错误 |
| 数据类型 | `BatteryStatsInfo`（Parcelable，字段 uid/userId/type/totalPowerMah）；`ConsumptionType` 枚举（`CONSUMPTION_TYPE_INVALID=-17` 起，含 APP/BLUETOOTH/IDLE/PHONE/RADIO/SCREEN/USER/WIFI/CAMERA/FLASHLIGHT/AUDIO/SENSOR/GNSS/CPU/WAKELOCK/ALARM）；`BatteryStatsInfoList=std::list<std::shared_ptr<BatteryStatsInfo>>`；`ParcelableBatteryStatsList`（IPC 序列化容器）；`StatsError`（见错误码）；`StatsUtils::StatsType`（`utils/native/include/stats_utils.h`，统计维度枚举）；`StatsUtils::INVALID_VALUE=-1`、`StatsUtils::DEFAULT_VALUE=0` |
| 获取方式 | `BatteryStatsClient::GetInstance()`（`DelayedRefSingleton` 单例，头文件 `battery_stats_client.h`）；内部经 `Connect()` 取 samgr 中 SA `POWER_MANAGER_BATT_STATS_SERVICE_ID`(=3304) 的 `IBatteryStats` 代理 |

### 语义与场景

| 子维度 | 内容 |
|---|---|
| 接口语义 | 客户端只做 IPC 转发，不持有业务状态。查询返回的是服务端累加型快照。**受理≠业务成功**：所有 `*Ipc` 交易一律返回 `ERR_OK`，业务错误（权限/系统API拒绝）经 `tempError` 出参与服务端 `lastError_` 原子变量回传，客户端存入 `tempError_`，须调 `GetLastError()` 探测 |
| 典型调用流程 | 取单例 → 方法内 `Connect()`（首次取代理并挂死亡通知）→ `proxy_->XxxIpc(...)` 同步 IPC → 服务端 Stub 入口调公共方法（`Permission::IsSystem()` 校验）→ 结果经 `[out]` 参数回填 → 客户端返回值给调用方 |
| 前置条件 | SA 3304 已注册（懒启动，`run-on-create: false`，首次调用触发拉起）；调用方为系统身份（否则服务端置 `ERR_SYSTEM_API_DENIED`）；`uid` 为有效应用 uid，`type` 为有效 `ConsumptionType` |
| 后置状态 | 查询为只读，不改统计状态；`Reset()` 清空服务端累加快照（不可回滚）；`SetOnBattery()` 切换电池供电态影响后续累加口径；`GetLastError()` 读取后清零 `lastError_`/`tempError_`（一次性） |

### 规格与约束

| 子维度 | 内容 |
|---|---|
| 权限与授权 | 系统API：服务端用 `Permission::IsSystem()`（来自 `power_manager:power_permission`）校验调用方系统身份，非系统调用置 `ERR_SYSTEM_API_DENIED`(202)；`Dump` 入口同样校验，非系统返回 `ERR_PERMISSION_DENIED`。无 `ohos.permission.*` 字符串权限声明（系统身份校验而非 token 权限） |
| 错误码 | `interfaces/inner_api/include/battery_stats_errors.h`：`ERR_OK=0`；`ERR_PERMISSION_DENIED=201`；`ERR_SYSTEM_API_DENIED=202`；`ERR_PARAM_INVALID=401`；`ERR_CONNECTION_FAIL=4600101`（连接 SA 失败）。服务端内部错误 `utils/native/include/stats_errors.h`：`E_STATS_GET_SYSTEM_ABILITY_MANAGER_FAILED`、`E_STATS_GET_SERVICE_FAILED`、`E_STATS_ADD_DEATH_RECIPIENT_FAILED`、`E_STATS_INNER_ERR`、`E_STATS_EXCEED_PARAM_LIMIT` 等（经 `ErrCodeOffset(SUBSYS_POWERMNG, STATS_MODULE_TYPE_SERVICE)` 偏移）。关键区分：201=权限拒绝、202=非系统API、401=参数非法、4600101=服务连接失败 |
| 线程与并发 | `BatteryStatsClient` 为 `DelayedRefSingleton`，`Connect()`/`ResetProxy()` 用 `std::mutex` 保护代理指针；服务端公共方法用 `std::lock_guard lock(mutex_)` 串行化查询，`lastError_` 为 `std::atomic_int32_t`。回调/死亡通知 `OnRemoteDied` 在 binder 线程触发 |
| 容量与配额 | `Dump` 参数个数上限：客户端 `PARAM_MAX_NUM=10`，`argc >= 10` 时返回 `"remote error"` 不下发；服务端 `Dump` 在 `isBootCompleted_` 为 false 时返回 `ERR_NO_INIT` |
| 稳定性等级 | Inner API 自由演进；详见 [api-conventions.md](api-conventions.md) |

### 知识关联

| 子维度 | 内容 |
|---|---|
| 上游依赖 | samgr（`ISystemAbilityManager` 取 SA 3304）；`power_manager:power_permission`（`Permission::IsSystem`）；IPC `iface_cast<IBatteryStats>` |
| 下游影响 | 查询触发服务端 `BatteryStatsCore::ComputePower()` 重算；`Reset` 清空统计；`Dump` 经 `BatteryStatsDumper::Dump` 输出文本快照 |
| 平级关联 | `IBatteryStats` SA IPC（本组是其客户端形态）；`@ohos.batteryStatistics` ArkTS 绑定（复用本组 client）；与 `thermal_manager` 经 `utils:batterystats_utils` 受限共享工具库 |

### 代码与符号

| 子维度 | 内容 |
|---|---|
| 接口定义 | `interfaces/inner_api/include/battery_stats_client.h`、`interfaces/inner_api/include/battery_stats_info.h`、`interfaces/inner_api/include/battery_stats_errors.h` |
| 实现入口 | `frameworks/native/src/battery_stats_client.cpp`（`BatteryStatsClient` 全方法）；`frameworks/native/src/battery_stats_info.cpp`（Parcelable 序列化） |
| IPC接口码/协议 | 经 `IBatteryStats` 代理（IDL 生成，见下一组）；版本脚本 `interfaces/inner_api/libbatterystats_client.map` |
| 测试参考 | `test/unittest/src/clienttest/stats_service_test.cpp`、`test/unittest/src/clienttest/stats_powermgr_test.cpp`（`GetAppStatsMah`/`GetPartStatsMah` 等用法）；fuzz：`test/fuzztest/batterystatsclient_fuzzer`、`test/fuzztest/getappstatsmah_fuzzer`、`test/fuzztest/dump_fuzzer` |

## IBatteryStats SA IPC（SA 3304 / IDL 生成 stub·proxy）

### 接口定义

| 子维度 | 内容 |
|---|---|
| 头文件与目标库 | IDL：`services/IBatteryStats.idl`；生成 stub/proxy 由 `services/BUILD.gn` 的 `idl_gen_interface("batterystats_interface")` 产出（`batterystats_proxy`、`batterystats_stub` 两个 source_set）。服务端库 `batterystats_service`（`libbatterystats_service.z.so`） |
| 关键方法 | `[ipccode 0] void GetBatteryStatsIpc([out] ParcelableBatteryStatsList, [out] int tempError)`；`void GetAppStatsMahIpc([in] int uid, [out] double, [out] int tempError)`；`void GetAppStatsPercentIpc(...)`；`void GetPartStatsMahIpc([in] int type, [out] double, [out] int tempError)`；`void GetPartStatsPercentIpc(...)`；`void GetTotalTimeSecondIpc([in] int statsType, [in] int uid, [out] unsigned long)`；`void GetTotalDataBytesIpc(...)`；`void ResetIpc()`；`void SetOnBatteryIpc([in] boolean)`；`void ShellDumpIpc([in] String[] args, [in] unsigned int argc, [out] String dumpShell)` |
| 数据类型 | `ParcelableBatteryStatsList`（IDL 顶部 `sequenceable BatteryStatsInfo..OHOS.PowerMgr.ParcelableBatteryStatsList;` 声明可序列化）；`tempError` 为 `int` 透传 `StatsError`；`statsType`/`type` 为 `int`（枚举强转） |
| 获取方式 | 客户端 `iface_cast<IBatteryStats>(sam->GetSystemAbility(POWER_MANAGER_BATT_STATS_SERVICE_ID))`；服务端 `BatteryStatsService` 继承 `SystemAbility`+`BatteryStatsStub`，`Publish()` 注册到 samgr |

### 语义与场景

| 子维度 | 内容 |
|---|---|
| 接口语义 | 跨进程查询耗电统计的 IPC 契约。所有 `*Ipc` 交易返回 `ERR_OK`（受理成功），业务结果与错误经 `[out]` 参数回传——`tempError` 携带 `StatsError`，`GetTotalTimeSecondIpc`/`GetTotalDataBytesIpc` 无 tempError 出参（其权限拒绝经服务端 `lastError_`，但这两个 Ipc 未回读 tempError，客户端 `GetTotalTimeSecond`/`GetTotalDataBytes` 也未读 tempError_，权限拒绝时仅返回 `ERR_OK`=0 值） |
| 典型调用流程 | client `Connect()` 取代理 → 调 `proxy_->XxxIpc(in, out, tempError)` → IDL 生成 proxy 编码 Parcel → stub `OnRemoteRequest` 按 IPC 码分发到 `BatteryStatsService::XxxIpc` → 调公共方法（权限校验+`core_->ComputePower()`）→ `lastError_` 读入 tempError 并清零 → 结果经 `[out]` 回填 |
| 前置条件 | SA 3304 已 Publish（懒启动首调拉起）；进程 `powermgr` 内运行；调用方进程具备系统身份 |
| 后置状态 | 查询触发 `ComputePower()` 重算（无副作用持久化）；`ResetIpc` 清空快照；每个 `*Ipc` 末尾 `StatsXCollie` 守护超时 |

### 规格与约束

| 子维度 | 内容 |
|---|---|
| 权限与授权 | 服务端公共方法入口 `Permission::IsSystem()` 校验；`ShellDumpIpc`→`ShellDump` 额外要求 `isBootCompleted_` |
| 错误码 | IPC 层一律 `ERR_OK`；业务错误透传 `StatsError`（201/202/401/4600101，定义见 `battery_stats_errors.h`） |
| 线程与并发 | stub 在 binder 线程执行；服务端公共方法 `std::lock_guard lock(mutex_)` 串行；`lastError_` 原子（注意：`GetTotalTimeSecondIpc`/`GetTotalDataBytesIpc` 不回读 tempError，多线程并发下 `lastError_` 可能被覆盖） |
| 容量与配额 | `ShellDumpIpc` 的 `argc` 经客户端限制 `<10`；每 Ipc 包裹 `StatsXCollie`（hicollie 超时守护） |
| 稳定性等级 | IPC 码冻结：IDL 方法顺序与 `[ipccode]` 为 ABI 契约，禁删改重排，新方法追加新码值 |

### 知识关联

| 子维度 | 内容 |
|---|---|
| 上游依赖 | IDL 工具 `build/config/components/idl_tool/idl.gni`；safwk `SystemAbility`；samgr SA 注册 |
| 下游影响 | `BatteryStatsCore`（统计重算）、`BatteryStatsParser`（读 power_average.json）、`BatteryStatsDumper`（dump 文本） |
| 平级关联 | `BatteryStatsClient` 是本 IPC 的客户端封装；与 powermgr 进程内其它 SA（power/battery/thermal/display 等）共进程 |

### 代码与符号

| 子维度 | 内容 |
|---|---|
| 接口定义 | `services/IBatteryStats.idl` |
| 实现入口 | stub 实现：`services/native/src/battery_stats_service.cpp`（`BatteryStatsService` 继承 `BatteryStatsStub`，头 `services/native/include/battery_stats_service.h`）；proxy/stub 生成配置：`services/BUILD.gn` |
| IPC接口码/协议 | IDL 自动分配（`GetBatteryStatsIpc` 显式 `[ipccode 0]`，其余自增）；生成物在 `${target_gen_dir}`（`*_proxy.cpp`/`*_stub.cpp`/`*_ipc_interface_code.h`），勿手改 |
| 测试参考 | `test/unittest/src/servicetest/stats_service_stub_test.cpp`、`test/unittest/include/servicetest/utils/stats_service_test_proxy.h`；fuzz：`test/fuzztest/batteryparcel_fuzzer`、`test/fuzztest/batterystatsClientcallback_fuzzer` |

## @ohos.batteryStatistics ArkTS 绑定（NAPI + Taihe/ANI）

### 接口定义

| 子维度 | 内容 |
|---|---|
| 头文件与目标库 | NAPI：`frameworks/napi/include/battery_stats.h`（产物 `libbatterystatistics.z.so`，`relative_install_dir = "module"`）；Taihe：`frameworks/ets/taihe/battery_stats/idl/ohos.batteryStatistics.taihe`（产物 `libbatterystats_taihe_native.z.so`） |
| 关键方法 | `getBatteryStats()`（Promise + Callback，返回 `BatteryStatsInfo[]`）；`getAppPowerValue(uid: number)` → 应用耗电毫安数；`getAppPowerPercent(uid: number)` → 应用耗电百分比；`getHardwareUnitPowerValue(type: ConsumptionType)` → 硬件耗电毫安数；`getHardwareUnitPowerPercent(type: ConsumptionType)` → 硬件耗电百分比 |
| 数据类型 | `ConsumptionType` 枚举（NAPI 导出 9 个值：`CONSUMPTION_TYPE_INVALID=-17`、`APP`、`BLUETOOTH`、`IDLE`、`PHONE`、`RADIO`、`SCREEN`、`USER`、`WIFI`；Taihe IDL 同前 9 值）；`BatteryStatsInfo` 结构（Taihe：`uid:i32`、`type:ConsumptionType`、`power:f64`） |
| 获取方式 | NAPI 模块名 `batteryStatistics`（`frameworks/napi/src/battery_stats_module.cpp` 注册）；Taihe 命名空间 `@ohos.batteryStatistics`（`loadLibraryWithPermissionCheck("batterystats_taihe_native.z", "@ohos.batteryStatistics")`） |

### 语义与场景

| 子维度 | 内容 |
|---|---|
| 接口语义 | 对 ArkTS 系统应用暴露耗电查询。NAPI 层 `getBatteryStats` 支持 Promise/Callback 双模式；`getAppPowerValue` 等四函数为同步返回。两套绑定均向下调 `BatteryStatsClient`（NAPI 经 `BatteryStats` 类，Taihe 经生成 impl） |
| 典型调用流程 | ArkTS 调 `@ohos.batteryStatistics.getAppPowerValue(uid)` → napi/taihe 绑定 → `BatteryStatsClient::GetAppStatsMah(uid)` → IPC → 服务端校验+重算 → 返回 double |
| 前置条件 | 调用方为系统应用（d.ts 标注 systemapi，非系统调用在 JS 引擎层即被拒）；syscap `SystemCapability.PowerManager.BatteryStatistics` 已适配 |
| 后置状态 | 只读查询；`getBatteryStats` 触发服务端 `ComputePower` |

### 规格与约束

| 子维度 | 内容 |
|---|---|
| 权限与授权 | 系统API：d.ts 声明 systemapi；服务端 `Permission::IsSystem()` 兜底校验，非系统返回 202 |
| 错误码 | NAPI 层 `StatsError` 映射（`frameworks/napi/src/napi_error.cpp` 与 Taihe `frameworks/ets/taihe/battery_stats/src/ohos.batteryStatistics.impl.cpp` 同表）：201 "Permission is denied"、202 "System permission is denied"、401 "Invalid input parameter."、4600101 "Failed to connect to the service."；参数非法（argc 超限/类型不符）抛 401 |
| 线程与并发 | napi 回调在 napi 线程；底层 client 线程安全（见 BatteryStatsClient 组） |
| 容量与配额 | NAPI `getBatteryStats` 最大 argc=1（Callback）；Taihe `GetBatteryStatsSync` 经 `@gen_async`/`@gen_promise` 生成异步包装 |
| 稳定性等级 | API评审冻结：d.ts 签名/错误码/枚举值受系统API评审约束，详见 [api-conventions.md](api-conventions.md) |

### 知识关联

| 子维度 | 内容 |
|---|---|
| 上游依赖 | `batterystats_client`（inner_api）；napi `ace_napi`；taihe `taihe_ffi_gen`（生成产物，勿手改） |
| 下游影响 | 无；纯查询投影层 |
| 平级关联 | NAPI 与 Taihe 是同一 @ohos.batteryStatistics 契约的两套实现（NAPI 旧引擎、Taihe/ANI 新引擎），对外函数集一致 |

### 代码与符号

| 子维度 | 内容 |
|---|---|
| 接口定义 | NAPI：`frameworks/napi/include/battery_stats.h`、`frameworks/napi/src/battery_stats_module.cpp`；Taihe IDL：`frameworks/ets/taihe/battery_stats/idl/ohos.batteryStatistics.taihe` |
| 实现入口 | NAPI：`frameworks/napi/src/battery_stats.cpp`；Taihe impl：`frameworks/ets/taihe/battery_stats/src/ohos.batteryStatistics.impl.cpp`、`frameworks/ets/taihe/battery_stats/src/ani_constructor.cpp` |
| IPC接口码/协议 | 无直接 IPC，复用 `BatteryStatsClient` |
| 测试参考 | NAPI fuzz：`test/fuzztest/napi_fuzzer`；Taihe 单测：`frameworks/ets/taihe/battery_stats/test/unittest/stats_taihe_native_test.cpp`、`stats_ani_constructor_test.cpp` |
