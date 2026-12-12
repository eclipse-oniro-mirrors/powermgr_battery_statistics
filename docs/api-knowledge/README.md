# battery_statistics API知识库

面向SDD需求开发的API知识导航，回答四类问题：本模块**提供哪些API**、每个API的**契约与约束**、典型需求场景**如何组合API**、新增/修改API要遵守**什么规范**。模块内部实现机制见兄弟目录 docs/knowledge/（存在，含 architecture/business-context/coding-standards/glossary/Entity/Technology；架构与术语见该目录）——两者互补：knowledge 解释"内部怎么实现"，本目录解释"API怎么用、怎么改"。

> 源码基线：`271a545acc0ececc746cfe0bb7c1501943df7c64` | 生成日期：2026-12-01 | 代码路径均相对仓根解析
> 文档与源码冲突时以源码为准，并应同步更新本目录文档。

## 按问题路由

| 问题 | 先读 |
|---|---|
| 本模块对外有哪些API面？各面的消费者与稳定性？ | [API清单](api-inventory.md) |
| 某个API的签名、语义、错误码、线程与权限约束？ | [API实体知识](battery_statistics-Api.md) |
| 一类需求场景应组合哪些API？用法骨架是什么？ | [API场景用法](battery_statistics-Api-Usage.md) |
| 新增/修改API的命名、错误码、兼容性与评审要求？ | [API设计与变更约束](api-conventions.md) |

## 模块速览

耗电统计服务（SA 3304，进程 `powermgr`，`libbatterystats_service.z.so`，懒启动 `run-on-create: false`）。对外 3 类 API 面：

- **Inner API（C++）**：`BatteryStatsClient` 单例（`interfaces/inner_api/include/`），IPC 转发至 SA 3304，导出符号由 `libbatterystats_client.map` 界定。自由演进。
- **SA IPC**：`IBatteryStats.idl` 经 `idl_gen_interface` 生成 stub/proxy，IPC 码冻结（追加不重排）。
- **ArkTS（@ohos.batteryStatistics）**：系统API，NAPI（`frameworks/napi/`）与 Taihe/ANI（`frameworks/ets/taihe/`）两套绑定，d.ts 在跨仓 `interface/sdk-js`。API评审冻结。

核心语义：**受理≠业务成功**——所有 IPC 交易返回 `ERR_OK`，业务错误（权限 202/连接 4600101）经 `tempError`/`lastError_` 回传，客户端须调 `GetLastError()` 探测。

## 与其他知识的关系

| 依赖 | 说明 |
|---|---|
| docs/knowledge/ | 存在（含 architecture/business-context/coding-standards/glossary/Entity/Technology）；术语/架构见该目录，涉及其内容时引用不重复定义 |
| `AGENTS.md` | 代码修改的路由入口与架构不变量；本目录可作为其中"API知识路由"的补充章节 |
| `bundle.json` / `batterystats.gni` | API面事实来源之一；清单以 `interfaces` 实际目录为准，声明与目录不一致时注明差异 |
| 跨仓 `interface/sdk-js` | `@ohos.batteryStatistics.d.ts` 本体所在，本仓只登记 kit 归属不展开 |
| 跨仓 `system_ability_definition.h` | SA ID `POWER_MANAGER_BATT_STATS_SERVICE_ID`(=3304) 定义所在，属跨仓同步点 |

## 维护规则

- **变更同步**：新增/修改/删除API（头文件、IDL、d.ts、IPC接口码、配置格式）的代码合入时，同步更新对应条目；[API清单](api-inventory.md)每个大版本后复查一次。
- **基线更新**：整目录重新生成时刷新源码基线与生成日期；单条目维护不动基线，但在条目内注明核实日期。
- **禁止编造**：所有条目必须落到真实代码路径；无法定位来源的写"待核实"并说明原因，不得臆测。
