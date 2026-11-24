# DPCK MISRA C:2012 偏离登记台账

> 依据：`docs/spec/DPCK_Coding_Standard.md` 第 13 节、`docs/spec/DPCK_Decisions.md` D5/D8。
> 适用范围：`include/`、`src/`、`port/` 全部 L0–L3 库源码。
> **状态说明**：本表已完成库内已有 `DEV-xx` 标注审计与台账建档；CI 已启用 `cppcheck` 与 GCC `-fanalyzer` 门禁，但商业 MISRA C:2012 插件扫描与第三方人工评审签收仍标记为「待执行 / 待签收」，不得冒称已取得 MISRA 正式合规证书。

## 一、已登记偏离条目

| 编号 | MISRA C:2012 规则 | 级别 | 适用范围与代码定位 | 技术理由 | 风险控制与验证措施 | 状态 |
|---|---|---|---|---|---|---|
| `DEV-01` | Dir 4.11 | Required | 快速内联 `run` 路径（如 `include/L2/ctrl/controller/dpc_pi_f32.h:69`、`dpc_pi_f64.h:70` 及同类 CLA/ISR 快环内联函数） | 10–200 kHz 快环及 C28x CLA 无法在每拍承担冗余参数检验分支 | ① `init` 与 `*_checked`/`*_step` CPU 入口完整校验指针、有限性与值域；<br>② 调试版启用 `DPC_ASSERT`；<br>③ L3 边界实施有限性与安全输出限幅；<br>④ 主机测试开启硬件浮点陷阱（`DPC_FLOAT_TRAPS=ON`） | 已登记，待人工签收 |
| `DEV-02` | Rule 15.5 | Advisory | 各模块 `init` / `*_checked` / `*_step` 开头参数校验段的提前返回 | 卫语句提前返回显著降低嵌套层级、提升可读性且杜绝失败路径误用未初始化字段 | 限制仅用于函数开头参数/状态检查；入口处先行将输出/实例清零或置为确定安全态后再返回错误码 | 已登记，待人工签收 |
| `DEV-03` | Dir 4.9 | Advisory | `include/L0/core/dpc_assert.h:34`（`DPC_ASSERT` 保留调用点行号）、`include/L0/core/dpc_compiler.h:61`（`DPC_STATIC_ASSERT` C99 负长度数组）、`DPC_LIKELY`/`DPC_UNLIKELY` | C99 函数无法捕获调用点 `__FILE__`/`__LINE__`、执行编译期断言或传递分支预测扩展 | 严格限定在 `include/L0/core/`；条件宏只求值一次且无副作用；`check_tree.py` 禁止高层代码引入平台宏 | 已登记，待人工签收 |
| `DEV-04` | Rule 1.2 | Advisory | `include/L0/core/dpc_compiler.h:24`（`always_inline`/`section`/`aligned`/`__restrict`）、`include/L0/core/dpc_math_backend.h:95`（CLA `__meisqrtf32`）、`port/armv7a/dpc_barrier.c`、`port/cortex_m/dpc_barrier.c`（`dmb`/`__asm__`）、`port/c28x/dpc_barrier.c`、`port/c28x/dpc_math_f32.c`（TMU `__sinpuf32`/`__sqrt`） | 实时段放置（RAMFUNC/OCM）、强制内联、弱序内存屏障及硬件加速指令无法用纯 ISO C99 表达 | 全部隔离在 `L0/core` 与 `port/`，由 Kconfig 唯一选择后端；各平台实编验证（GCC / ARM GCC / TI C2000 CGT / MSVC）均开启严格告警当错误处理 | 已登记，待人工签收 |
| `DEV-05` | Rule 2.5 | Advisory | `include/L1/math/dpc_const_f32.h`、各模块公共头文件模式宏及 Kconfig 生成的 `DPC_CFG_*` | 公共常量、模式枚举宏及配置开关面向外部调用方公开，库内部不一定全部引用 | 由 `dpck.h` 与独立单头 C/C++ 自包含编译检查确保所有公开宏命名符合 `DPC_` / `DPC_CFG_` 前缀且无冲突 | 已登记，待人工签收 |

## 二、后续工具扫描闭环要求

在具备 `cppcheck`（MISRA C:2012 插件）、`clang-tidy` 及 GCC 13 `-fanalyzer` 的环境（如 Linux CI）中执行全库扫描后：

1. 任何**未落入 `DEV-01`..`DEV-05`** 的 Mandatory/Required 告警必须修改源码消除，不得静默抑制；
2. 确需新增偏离的，须先在本表追加 `DEV-06+`、注明影响文件与缓解措施，并在源码对应行补齐 `/* MISRA 偏离 DEV-xx：... */` 注释；
3. 本表最终须由至少一名非作者评审人签字确认，方可关闭 D8 的 MISRA 评审条款。
