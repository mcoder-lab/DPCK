# DPCK 设计决策记录

> 版本：v1.0 日期：2026-11-18 状态：**已决定**
> 这份文档记录已经定下来的设计决策。架构规划（`DPCK_Architecture_Plan.md`）和编码规范（`DPCK_Coding_Standard.md`）与本文冲突时，以本文为准。
> 修改任何一条决策，都要新增一条记录，写明原因，不能直接改原文。

| 编号 | 决策 | 一句话结论 |
|------|------|-----------|
| D1 | 命名与前缀 | 库名 `dpck`，代码符号前缀 `dpc_` / `DPC_` |
| D2 | 数值类型与后缀 | 所有数值相关 API **一律带精度后缀** `_f32/_f64/_q31/_q15`，不提供无后缀别名 |
| D3 | f64 兼容路线 | f32 手写主源；f64 由生成器从 f32 自动生成并提交仓库；首批覆盖 L1/L2（开放时间已由 D9 提前到 M2） |
| D4 | 目标平台、参考板、工具链 | ~~第一梯队：主机 + STM32G474 + F280039C~~（**已被 D9 取代**） |
| D5 | C 语言标准 | C99 基线，严格模式编译；公共头文件兼容 C++ |
| D6 | 许可证 | Apache-2.0 |
| D7 | 注释与源文件编码 | 重点部位必须写中文注释；UTF-8 无 BOM；中文只出现在注释里 |
| D8 | 质量门槛 | MISRA C:2012 + 全工具链零警告 + 静态分析零告警 + 覆盖率门槛 + 模块"完成定义" |
| D9 | 首批平台调整 | 第一梯队：主机 + **Zynq-7000（Cortex-A9）** + ~~F2837xD~~（C2000 部分**已被 D12 修改**） |
| D10 | 配置体系 | **Kconfig（kconfiglib）是唯一配置来源**，生成 `DPC_CFG_` 宏，全部为 0/1 |
| D11 | 目录结构 | include 与 src 镜像；按层分目录；port 按 CPU 架构；所有相关目录遵循镜像原则 |
| D12 | 首批平台确认 | **Zynq-7000** + **F28377S**（单核 C28x + CLA）；F2837xD 降为第二梯队 |
| D13 | 公共头文件路径与分层目录 | 公共头直接放在 `include/`，分层目录统一为 `L0`–`L3` |
| D14 | ARM Cortex-M 与 Studio | 新增 `PLATFORM_CORTEX_M`（M4F/M7F）与零命令行一键工程导出工具 `DPCK Studio` |
| D15 | 算法核心与硬件驱动边界 | `L0`–`L3` 永久保持零外设寄存器纯算法；新增独立可选 `bsp/` 硅片级参考外设驱动层 |
| D16 | 开源入库 100% 业务脱敏 | 严禁任何商业产品型号、单板位号、私有协议或临时节点标识进入仓库 |
| D17 | 赛道聚焦与阶段优先级 | `v2.1`–`v3.0` 全线聚焦数字电源（DC-DC / AC-DC / DC-AC 与储能并网），国际化延后至 `v3.1+` |
| D18 | 双通道统一实时诊断底座 | 标准化 `MOD_DIAG_MAILBOX` 仿真器零停机内存邮箱 + 隔离 UART/CAN `dpc_dbg_proto` 流 |
| D19 | 三线协同开关级仿真 | 内置逐周期开关级 C99 功率级求解器 + QSPICE/PLECS/Simulink 导出器 + 自动生成全量 Python 绑定 |
| D20 | 新一代桌面工作台架构 | 采用 `PySide6` + `PyQtGraph` 对标 VESC Tool，无头核心引擎与 GUI 视图严格解耦 |
| D21 | 工业安全合规与生态分发 | CI 自动化 MISRA C:2012 与栈深/WCET 账本、电源功能安全基元、便携 `.exe`/PyPI/CMSIS-Pack 分发 |

---

## D1 命名与前缀

**决定**

| 对象 | 规则 | 示例 |
|------|------|------|
| 库名、仓库名、CMake 目标、目录名 | `dpck` | `dpck/`、`dpck::dpck`、`#include "dpck/ctrl/dpc_pi.h"` |
| Python 工具包 | `dpck_tools` | `python -m dpck_tools.design.type3` |
| 函数 | `dpc_` 前缀，小写下划线 | `dpc_pi_run_f32()` |
| 类型 | `dpc_` 前缀，`_t` 结尾 | `dpc_pi_f32_t` |
| 宏、常量 | `DPC_` 前缀，大写 | `DPC_STATIC_INLINE`、`DPC_M_PI_F32` |
| 用户配置宏 | `DPC_CFG_` 前缀 | `DPC_CFG_ENABLE_F64` |
| 枚举值 / 状态码 | `DPC_` 前缀 | `DPC_OK`、`DPC_ERR_PARAM` |
| 源文件、头文件 | `dpc_` 前缀 | `dpc_pi.h`、`dpc_pi_f32.c` |
| 内部（非公开）符号 | `dpc_priv_` 前缀 | `dpc_priv_wrap_angle_f32()` |
| 头文件保护宏 | `DPC_<文件名大写>_H` | `DPC_PI_F32_H` |

**补充规则**

- 不使用双下划线（`__`）或"下划线 + 大写字母"开头的标识符。这些在 C/C++ 中是保留给编译器的，而我们的公共头文件要兼容 C++。
- 数学常量加 `M_` 段，避免和模块名冲突。例如 π 写成 `DPC_M_PI_F32`，而不是 `DPC_PI_F32`（`dpc_pi` 是 PI 控制器模块）。

**理由**

库名保留完整的 `dpck`，便于识别和检索；代码前缀用 `dpc`，短一些，中断代码里读写都更顺手。include 路径里带 `dpck/`，可以避免和用户工程里的同名文件冲突。

---

## D2 数值类型与函数后缀

### D2.1 基础数值类型

| 类型 | 定义 | 用途 |
|------|------|------|
| `dpc_f32_t` | `float`（32 位 IEEE-754） | 主线，所有平台 |
| `dpc_f64_t` | `double`（64 位 IEEE-754） | 主机仿真、精度参考、有 FPU64 的平台、长时间累加 |
| `dpc_q31_t` | `int32_t`，Q1.31 | 无 FPU 平台的热点内核 |
| `dpc_q15_t` | `int16_t`，Q1.15 | 无 FPU 平台、对内存敏感的场合 |
| `dpc_f16_t` | **保留名称，暂不实现** | 以后可能用于 Cortex-M55 Helium |

`dpc_types.h` 里用编译期断言检查：`sizeof(float)` 和 `sizeof(double)` 的位宽分别是 32 和 64（按 `CHAR_BIT` 换算，兼容 C2000 的 16 位 char）。不满足就直接编译失败，不会悄悄降低精度。

### D2.2 后缀规则

**决定：凡是函数签名或结构体成员里出现浮点 / 定点数值的 API，一律带精度后缀；与数值无关的 API 不带后缀。**

| 情况 | 是否带后缀 | 示例 |
|------|-----------|------|
| L1/L2 算法 | 带 | `dpc_pi_run_f32()`、`dpc_svpwm_run_f32()` |
| L3 应用（包括电机、电源） | 带 | `dpc_mc_fast_step_f32()`、`dpc_buck_fast_step_f32()` |
| 数值相关的类型 | 带 | `dpc_pi_f32_t`、`dpc_pi_cfg_f32_t`、`dpc_dq_f32_t` |
| 数值无关的模块（状态机、故障字管理、版本查询） | 不带 | `dpc_fsm_run()`、`dpc_fault_set()`、`dpc_version_get()` |
| 常量 | 带 | `DPC_M_PI_F32`、`DPC_M_PI_F64` |

**后缀位置：始终在最后**（类型名在 `_t` 之前）：

```
函数：dpc_<模块>_<动作>_<后缀>            dpc_pi_init_f32
类型：dpc_<模块>[_<子名>]_<后缀>_t        dpc_pi_f32_t、dpc_pi_cfg_f32_t
常量：DPC_<名称>_<后缀大写>               DPC_M_SQRT3_F32
```

**不提供无后缀的通用别名**（例如不提供 `dpc_pi_run()` 或 `dpc_real_t`）。

**理由**

1. **同一个固件里可以混用不同精度**。例如在 F28P65x 上，电流环用 f32，电能累计和并网 PLL 的相位累加用 f64；在主机上，用 f64 版本做 f32 版本的精度参照。用宏切换的通用类型做不到这一点。
2. **以后加定点版本时 API 不用改**。L3 电机应用计划在 M4 阶段为 M0+ 提供 `_q31` 版本，如果现在不带后缀，到时就得改所有调用方。
3. **精度一眼可见**，不会因为改了某个配置宏，导致整个工程的精度悄悄变化。
4. 和 CMSIS-DSP 的命名习惯一致，嵌入式工程师上手快。

用户如果嫌后缀长，可以在自己的工程里定义别名宏。库本身不提供，避免精度歧义。

### D2.3 公共向量类型（L1 定义，全库通用）

```c
typedef struct { dpc_f32_t a, b, c; }        dpc_abc_f32_t;   /* 三相量 */
typedef struct { dpc_f32_t alpha, beta; }    dpc_ab_f32_t;    /* 静止坐标系 αβ */
typedef struct { dpc_f32_t d, q; }           dpc_dq_f32_t;    /* 旋转坐标系 dq */
typedef struct { dpc_f32_t sin, cos; }       dpc_sincos_f32_t;
```

f64、q31、q15 各有一套同构的类型。用命名成员而不是数组 `[3]`，可以避免下标写错，代码也更容易读。

### D2.4 物理量与角度约定

| 项目 | 约定 |
|------|------|
| 浮点 API 单位 | 国际单位制：V、A、Ω、H、Wb、s、rad、rad/s、W |
| 定点 API 单位 | 标幺值，范围 [-1, 1)；基值在应用配置里给出 |
| 绝对角度 | 范围 [0, 2π) |
| 角度差、角度误差 | 范围 [-π, π) |
| 电角度 / 机械角度 | 变量名分别以 `_e` / `_m` 结尾：`theta_e`、`w_m` |
| 角速度 / 频率 | `w` 表示 rad/s，`f` 表示 Hz，不用含糊的 `freq`、`speed` |
| 转速（用户接口） | 只有面向用户的命令接口允许用 rpm，名称必须带 `_rpm` |
| 采样周期 | `ts` [s]；开关周期 `t_sw` [s]；开关频率 `f_sw` [Hz] |

---

## D3 f64 兼容路线

### D3.1 决定

1. **f32 是唯一手写的主源**。
2. **f64 版本由生成器 `tools/gen_precision.py` 从 f32 源码自动生成**。生成结果提交到仓库，可以正常阅读、调试和做静态分析。
3. **CI 检查一致性**：重新生成一遍，和仓库里的 f64 文件比对，有差异就失败，防止有人手改 f64 文件。
4. **覆盖范围分阶段**：

| 阶段 | f64 覆盖 |
|------|---------|
| M0–M2 | 不开放 f64，但 f32 代码从第一天起就按"可生成规则"写（见 D3.3），生成器在 M0 就写好并在 CI 中运行 |
| M3 | 开放 L1、L2 的 f64 版本（API 已稳定） |
| M3 之后 | L3 默认只提供 f32；需要 f64 的应用按需生成；L3 内部需要高精度的地方（电能累计、长时间相位累加）直接调用 L2 的 f64 组件 |

5. 通过配置 `DPC_CFG_ENABLE_F64`（0/1）控制是否编译 f64 版本，默认 0。

### D3.2 文件组织（每种精度一对文件）

```
include/dpck/ctrl/dpc_pi.h        ← 聚合头：根据配置包含下面各精度的头文件
include/dpck/ctrl/dpc_pi_f32.h    ← 手写
include/dpck/ctrl/dpc_pi_f64.h    ← 生成（文件头注明"自动生成，请勿手改"）
src/ctrl/dpc_pi_f32.c             ← 手写
src/ctrl/dpc_pi_f64.c             ← 生成
src/ctrl/dpc_pi_q31.c             ← 手写（定点不能自动生成）
```

一种精度对应一对文件，生成器只需要做文件到文件的转换，逻辑简单可靠。用户也可以只把需要的精度加入工程。

### D3.3 f32 源码的"可生成规则"（编码规范里强制执行）

| 规则 | 原因 |
|------|------|
| 浮点字面量统一写成 `1.0f`、`2.5e-3f` 的格式（必须有小数点和小数部分，以 `f` 结尾），不写 `1.f`、`.5f`、`1e3f` | 生成器用固定的正则去掉 `f`，格式统一才不会漏改或误改 |
| 不直接调用 `<math.h>`（`sinf`、`sqrtf` 等），一律通过 `dpc_sin_f32()`、`dpc_sqrt_f32()` 等封装调用 | 生成器把 `_f32` 换成 `_f64`；同时让硬件后端（TMU、CORDIC）可替换 |
| 精度相关的常量用宏：`DPC_EPS_F32`、`DPC_M_PI_F32` | 生成器能对应替换 |
| 不依赖 `float` 的位模式（不做位操作技巧） | f64 下会出错；真要用，放进 port 层分别实现 |
| 只适用于 f32 的代码，用 `/* DPC_GEN_F32_ONLY_BEGIN */ … /* DPC_GEN_F32_ONLY_END */` 包起来，并在旁边给出 f64 的替代写法 | 生成器按标记处理 |
| 测试容差不写死，用 `DPC_TEST_TOL_F32` / `_F64` | 同一套测试用例可以跑两种精度 |

### D3.4 平台注意事项

| 平台 | f64 情况 |
|------|---------|
| 主机 | 原生支持，是精度参考 |
| C2000 F28P65x、F2838x（FPU64） | 硬件支持，可在快速环路中使用 |
| C2000 F28003x 等（只有 FPU32） | 软件模拟，很慢，**禁止在中断里使用** |
| Cortex-M7（双精度 FPU，例如 STM32H7） | 硬件支持 |
| Cortex-M4F/M33 | 软件模拟，禁止在中断里使用 |
| C2000 COFF ABI | **不支持**（`double` 只有 32 位）。整个库只支持 EABI |

TMU、CORDIC 这些硬件加速只支持单精度，f64 版本的三角函数、开方一律走 `<math.h>` 或通用多项式实现。

---

## D4 目标平台、参考板与工具链

> **注意：本条的第一梯队平台和参考板已被 D9 取代**，保留原文以便追溯。

### D4.1 平台分级

| 梯队 | 平台 | 要求 |
|------|------|------|
| **第一梯队** | 主机 x86-64（Linux、Windows） | 每次提交：编译 + 全部测试 + 仿真回归 |
| | ARM Cortex-M4F（STM32G474） | 每次提交：编译；每次发版：上板测试 + 周期数基准 |
| | TI C2000 C28x + FPU32 + TMU（F280039C），**含 CLA 子集** | 同上 |
| **第二梯队** | Cortex-M0+（STM32G071，纯定点 Q15/Q31 路径） | 每次提交编译；按需上板 |
| | RISC-V RV32IMAFC（CH32V307） | 同上 |
| | Cortex-M7（STM32H743，已在 `v1.5.0` 进入 CI 交叉编译门禁） | 每次提交交叉编译；支持硬件 f64 |
| | C2000 FPU64（F28P65x） | 同上 |
| **第三梯队** | IAR、Keil（armclang）、Cortex-M33/M55、AURIX、Renesas RA/RX | 兼容编译检查 |

### D4.2 参考板

| 用途 | 控制板 | 功率板 / 配套 |
|------|-------|--------------|
| ARM 主平台 | NUCLEO-G474RE | 电机：X-NUCLEO-IHM08M1（低压三相逆变，可配三电阻 / 单电阻）<br>数字电源：B-G474E-DPOW1（ST 数字电源 Buck-Boost 探索板） |
| C2000 主平台 | LAUNCHXL-F280039C | 电机：BOOSTXL-DRV8323RS<br>数字电源：BOOSTXL-BUCKCONV |
| 电机 | — | 低压 PMSM（24/48 V），**同时带增量编码器和霍尔**，有感、无感、霍尔三种模式都能在同一台电机上对比 |
| 第二梯队 | NUCLEO-G071RB、CH32V307 评估板、NUCLEO-H743ZI2、LAUNCHXL-F28P65X | 复用上面的功率板（通过转接板） |

- 采购前请核对型号的当前供货情况。
- PFC、LLC、DAB、并网逆变等**高压**应用的功率板应单独选型；**高压调试必须配备隔离电源、差分探头与独立硬件保护联锁**，在上电前单独完成电气安全评估。

### D4.3 工具链

| 平台 | 主工具链 | 说明 |
|------|---------|------|
| 主机 | GCC、Clang、MSVC | MSVC 必须支持，因为 PLECS DLL / Simulink S-Function 在 Windows 上常用它 |
| Cortex-M | arm-none-eabi-gcc | 主工具链；IAR、armclang 做兼容编译 |
| C2000 | TI C2000 CGT（**EABI**） | 用当前 LTS 版本；CLA 子集单独编译 |
| RISC-V | riscv-none-elf-gcc（或厂商提供的 GCC） | |
| 构建 | CMake ≥ 3.20 | 另外为 CCS、Keil、IAR 提供源文件清单，方便直接加入工程 |
| 测试 | Unity（ThrowTheSwitch） | 纯 C，主机和目标板都能跑 |
| Python | ≥ 3.10，numpy / scipy / python-control / matplotlib | |

**所有工具链的具体版本号在 CI 中锁定**，升级工具链要走单独的变更流程。

---

## D5 C 语言标准

**决定**

1. **基线 C99**。库代码必须能以 `-std=c99 -pedantic-errors` 编译通过。
2. **禁止**：变长数组（VLA）、`<setjmp.h>`、可变参数函数、递归、动态内存、`goto`。
3. **可以用的 C99 特性**：定宽整型 `<stdint.h>`、`//` 注释、`static inline`、`for` 内声明变量、`.c` 文件里的指定初始化器。
4. **C11 特性按条件使用**：`_Static_assert` 通过 `DPC_STATIC_ASSERT` 宏封装，编译器不支持时退回到 C99 写法（负长度数组 typedef）。
5. **公共头文件必须兼容 C++**：带 `extern "C"`；头文件里不用指定初始化器、复合字面量和 `restrict` 关键字（统一用 `DPC_RESTRICT` 宏）。
6. MSVC 使用 `/std:c11` 编译（MSVC 没有单独的 C99 模式，C11 模式覆盖了我们用到的 C99 子集）。

**理由**：C99 是所有目标工具链（包括 TI C2000、IAR、Keil、MSVC）都能稳定支持的最高公共标准；C11 的原子操作和线程库在嵌入式工具链上支持不一，我们也用不到。

---

## D6 许可证

**决定：Apache-2.0。**

- 每个源文件开头写 `SPDX-License-Identifier: Apache-2.0`。
- 仓库根目录放 `LICENSE` 和 `NOTICE`。

**理由**

1. 宽松许可证，用户可以把它用在闭源商业产品里，不需要公开自己的代码。
2. 有明确的专利授权条款，对控制算法这种容易涉及专利的领域更稳妥。
3. 和 CMSIS-DSP（同为 Apache-2.0）兼容，可以直接把它当作可选后端链接进来。

**由此带来的约束（必须遵守）**

| 禁止 | 原因 |
|------|------|
| 拷贝或改写 GPL / LGPL 代码（例如 VESC 固件） | 和 Apache-2.0 冲突，会把整个库"传染"成 GPL |
| 拷贝 TI C2000Ware / DCL / MotorControl SDK、ST MCSDK 等厂商库的源码 | 这些厂商许可通常限制只能用在自家芯片上，和跨平台目标冲突 |
| 照抄论文附带的代码（没有明确许可证时） | 版权不清楚 |

**允许**：依据论文、教材、公开的应用笔记里的公式和原理**自己实现**，并在文件头里注明参考文献。

> 说明：如果 DPCK 以后定位为公司内部闭源产品，许可证需要改成专有许可。这是商业和法务层面的决定，我不是律师，正式发布前建议请法务确认。上面"禁止拷贝"的约束无论用哪种许可证都适用。

---

## D7 注释与源文件编码

**决定**

1. **重点部位必须写中文注释**，具体范围、格式和模板见 `DPCK_Coding_Standard.md` 第 4 章。概括起来：
   - 每个公共 API 都有中文 Doxygen 注释，写明单位、取值范围、调用上下文、实时性；
   - 每个结构体成员都写明含义、单位和范围；
   - 算法关键步骤（离散化公式、系数含义、坐标变换约定）写清楚推导依据；
   - 每处饱和、抗饱和、限幅、保护分支写明"为什么这样处理"；
   - 每个魔数写明来源；
   - 每处 MISRA 偏离写明偏离编号和理由。
2. **注释写"为什么"，不写"做什么"**。代码本身能说明的事情不要重复。
3. **源文件编码：UTF-8 无 BOM，LF 换行**，由 `.editorconfig` 和 `.gitattributes` 强制执行。
4. **中文只出现在注释里**，标识符、字符串字面量、宏名里不出现中文。
5. 各工具链的设置：
   - MSVC 必须加 `/utf-8`。否则 MSVC 会按 GBK 解读源文件，行尾的中文字符可能"吃掉"换行符，导致下一行代码被当成注释，而且编译不会报错，非常隐蔽。CMake 里统一加这个选项。
   - Keil µVision 编辑器设置为 UTF-8（Edit → Configuration → Encoding），否则显示乱码（不影响编译）。
   - CCS、IAR、VS Code 默认支持 UTF-8。
6. Doxygen 设置 `OUTPUT_LANGUAGE = Chinese`、`INPUT_ENCODING = UTF-8`。

---

## D8 质量门槛

**决定：一个模块达到下面所有条件，才算"完成"（Definition of Done）。**

| # | 条件 |
|---|------|
| 1 | 有算法设计文档（`docs/algorithms/`）：原理、离散化、参数整定、局限性、参考文献 |
| 2 | 有 Python 参考实现和黄金向量 |
| 3 | 单元测试通过；L0–L2 语句覆盖率 ≥ 95%，分支覆盖率 ≥ 90%；L3 语句覆盖率 ≥ 85% |
| 4 | 和黄金向量逐点比对通过（容差按 D3.3 的宏） |
| 5 | 边界测试：极限输入、NaN/Inf 输入、极端参数、`init` 拒绝非法参数 |
| 6 | 长时间运行测试：至少 10⁸ 步，验证没有漂移和发散（积分器、角度、振荡器、滑动平均） |
| 7 | 第一梯队所有工具链**零警告**编译（`-Wall -Wextra -Wconversion -Wdouble-promotion -Wshadow -Wundef -Werror` 及其他编译器的等价选项） |
| 8 | cppcheck（含 MISRA 插件）、clang-tidy、GCC `-fanalyzer` **零告警**，或者每条都有登记过的偏离 |
| 9 | 主机测试在 ASan + UBSan 下通过，并且打开浮点异常陷阱（除零、无效运算、溢出）时也通过 |
| 10 | 第一梯队目标板上有周期数基准记录 |
| 11 | 中文注释符合编码规范第 4 章（评审时逐项检查） |
| 12 | 至少一人代码评审，按编码规范第 12 章的评审清单逐项确认 |
| 13 | L3 模块额外要求：SIL 闭环仿真用例通过，并且在参考板上闭环运行验证 |
| 14 | 有 Kconfig 选项和中文 help，`select` 依赖完整（随机配置测试通过）（D10 新增） |

功能安全认证（IEC 61508 / ISO 26262 / IEC 60730）**暂不作为目标**，但上面的门槛已经覆盖了认证所需的大部分基础工作；以后需要认证时，再补充需求追溯和 MC/DC 覆盖率。

---

## D9 首批平台调整为 Zynq-7000 与 F2837xD（修改 D4、D3）

> **注意：本条中和 F2837xD 有关的内容已被 D12 修改**（实际平台为单核的 F28377S），保留原文以便追溯。

> 日期：2026-11-18。原因：项目首先在 Zynq 平台和 28377 平台上使用。
> 本条**取代 D4.1、D4.2 的第一梯队和参考板部分**，**修改 D3.1 的 f64 开放时间**；D4.3 的工具链表格按本条补充。

### D9.1 平台理解（如有出入请指出）

| 你说的平台 | 本规划的理解 | 如果不是这样 |
|-----------|-------------|-------------|
| Zynq | **Zynq-7000 系列（双核 Cortex-A9 + FPGA）**，例如 XC7Z010/020/030 | 如果是 Zynq UltraScale+ MPSoC，需要的是 Cortex-A53（AArch64）或 Cortex-R5F 的移植，`port/` 和工具链文件不同 |
| DSP28337 | **TI TMS320F28377D（F2837xD 系列，C28x 双核 + 双 CLA）** | 如果是单核的 F28377S，在 Kconfig 里选 `F2837xS`，没有 CPU2 配置，其余相同 |

### D9.2 新的平台分级

| 梯队 | 平台 | 要求 |
|------|------|------|
| **第一梯队** | 主机 x86-64（Linux、Windows） | 每次提交：编译 + 全部测试 + 仿真回归 |
| | **Zynq-7000 Cortex-A9，裸机 / FreeRTOS**（CPU0、CPU1） | 每次提交：编译 + QEMU 上跑单元测试；每次发版：上板测试 + 执行时间基准 |
| | **F2837xD C28x**（CPU1 + CLA、CPU2） | 每次提交：编译（C28x 和 CLA 分别编译）；每次发版：上板测试 + 周期数基准 |
| **第二梯队** | Zynq-7000 Linux 用户态（只用于慢速环和工具） | 每次提交编译 |
| | STM32G474（Cortex-M4F）、F280039C、F28P65x | 每次提交编译；里程碑上板 |
| **第三梯队** | Zynq UltraScale+（A53/R5F）、Cortex-M0+/M7/M33/M55、RISC-V、IAR、Keil、AURIX、Renesas | 只做编译检查（按需加入） |

### D9.3 参考硬件

- 以 **Zynq-7000 开发板** 与 **F28377S 控制板** 为主要验证载体：
  - Zynq-7000：ZedBoard、PYNQ-Z2 或 Zynq-7020 开发板（如 ALINX AX7020）；
  - F2837x：LAUNCHXL-F28377S / LAUNCHXL-F28379D；
  - ARM Cortex-M：NUCLEO-G474RE / NUCLEO-F446RE / NUCLEO-H743ZI2。
- 低压电机测试可配 24/48 V PMSM（同时带增量编码器和霍尔）；高压应用的电气与保护安全评估按 D4.2 单独进行。

### D9.4 工具链

| 平台 | 工具链 | 关键选项 |
|------|-------|---------|
| Zynq-7000 裸机 / FreeRTOS | `arm-none-eabi-gcc`。上板构建用 Vitis 自带的版本；CI 用 Arm 官方发布的 Arm GNU Toolchain（不需要安装 Vitis） | `-mcpu=cortex-a9 -mfpu=vfpv3 -mfloat-abi=hard` |
| Zynq-7000 Linux 用户态 | `arm-linux-gnueabihf-gcc` | 同上 |
| F2837x C28x | TI C2000 CGT（**EABI**） | `--abi=eabi --float_support=fpu32 --tmu_support=tmu0 --vcu_support=vcu2` |
| F2837x CLA | TI C2000 CGT（同一编译器） | `--cla_support=cla1`，单独编译 `.cla` 文件 |
| 集成开发环境 | Vitis（Zynq）、CCS（F2837x） | 集成方式见 `DPCK_Kconfig.md` 第 10 节 |

Zynq 库代码统一用 `-mfpu=vfpv3` 编译，**不启用 NEON**：NEON 的浮点运算不完全符合 IEEE（非正规数会被当成 0），而且标量控制环路用 NEON 也得不到加速。

### D9.5 平台特性带来的设计结论

| 平台特性 | 结论 |
|---------|------|
| Zynq Cortex-A9 有硬件双精度（VFPv3） | f64 在 Zynq 上可以用于快速环路，Zynq 的 defconfig 默认打开 f64 |
| F2837x 只有 FPU32 | f64 是软件模拟；F2837x 的 defconfig 默认关闭 f64，开启时 Kconfig 提示禁止在中断中使用 |
| F2837x 有 TMU | F2837x 默认三角函数、开方、除法后端为 TMU |
| Cortex-A9 弱序内存、双核 | 新增 `DPC_MEM_BARRIER()`；参数影子机制必须使用；**库实例不跨 CPU 核共享**（核间通信属于 BSP） |
| Zynq 的 Cache / DDR 抖动 | 新增 `DPC_FASTDATA`；热点代码和数据可以通过 Kconfig 段名放进 OCM；基准必须记录最坏情况 |
| Zynq 中断里用浮点 | 移植文档（`docs/porting/zynq7000.md`）写明：必须确认 BSP 的中断入口保存了 VFP 寄存器 |
| Zynq 软件保护响应慢 | 硬件快速保护在 PL 实现；库的保护模块只作第二道防线 |
| F2837x CPU 和 CLA 的 `int` 宽度不同（16 位 / 32 位） | 共享结构体只用定宽类型并静态断言大小（编码规范已要求不用裸 `int`） |
| F2837x 双核、Zynq 双核 | 每个核一份 Kconfig 配置 |
| 非正规数处理各平台不同（C28x 当 0 处理，A9 VFP 和 x86 按 IEEE 处理） | 滤波器、观测器状态加非正规数保护（Kconfig 可关），保证各平台结果一致 |

---

## D10 采用 Kconfig 作为唯一配置来源

> 日期：2026-11-18。本条取代架构规划早期版本中"手工复制 `dpc_config_template.h`"的方案。详细规划见 `DPCK_Kconfig.md`。

**决定**

1. 平台、精度、数学后端、段放置、调试选项、模块启用、容量参数，**全部由 Kconfig 配置**；生成的头文件不允许手改。
2. 工具用 **kconfiglib**（纯 Python，Windows、Linux 都能用），由 `tools/kconfig/dpc_kconfig.py` 统一封装。
3. Kconfig 符号不带前缀（`MOD_PI`），生成时加 **`DPC_CFG_`** 前缀；**每个布尔符号都生成为 0 或 1**，配合 `#if` 和 `-Wundef` 使用。
4. **每个 Kconfig 文件和它所配置的源码放在同一目录**；模块符号和源文件按命名约定对应，源文件清单自动生成，不手工维护。
5. **上层 select 下层，下层不引用上层**，和代码的分层规则一致；只 select 没有依赖条件的普通模块符号。
6. 每个平台、每个 CPU 核一份 defconfig，放在 `configs/`，由 `savedefconfig` 生成。
7. 库代码只包含 `dpck/core/dpc_config.h`；它再包含生成的 `dpc_autoconf.h` 和固定的一致性检查 `dpc_config_check.h`。
8. 同一份配置驱动 CMake、Vitis、CCS 和主机测试；不用 CMake 的工程通过导出脚本获得源码包。

**理由**：模块多（超过 150 个）、平台多、依赖关系复杂，手写配置头文件一定会出错。Kconfig 能自动处理依赖、在界面里拦截非法组合，配置界面本身就是文档；它在嵌入式领域（Linux、Zephyr、RT-Thread、ESP-IDF 等）被广泛使用，团队成员容易上手。

---

## D11 目录结构

> 日期：2026-11-18。完整目录树见架构规划第 10 节。

**决定**

1. `include/dpck/` 放公共头文件，`src/` 放源文件，**两者目录结构完全一致**。对外交付二进制库时只需要 `include/` 和生成的配置头。
2. 目录按层划分：`core`（L0）、`math`/`dsp`（L1）、`ctrl`/`pe`（L2）、`app`（L3）。L2 再按功能分组：`ctrl/{controller,ref,observer,ident}`、`pe/{sync,modulation,measure,protect}`。
3. `port/` **按 CPU 架构划分，不按芯片划分**：`generic`、`host`、`armv7a`、`c28x`（含 `cla`）。芯片差异（段名、核数）由 Kconfig 表达。
4. **镜像原则**：同一模块在 `src/`、`test/unit/`、`test/golden/`、`benchmark/cases/`、`tools/dpck_tools/ref/`、`docs/algorithms/` 中的相对路径相同。
5. 所有脚本和离线工具都放在 `tools/` 下；第三方代码放 `third_party/`，保留原许可证。
6. 构建产物一律放在 `build/<配置名>/`，不提交版本库；源码目录里不生成任何文件。
7. include 统一写成带完整路径的形式：`#include "dpck/ctrl/controller/dpc_pi.h"`。

---

## D12 首批平台确认：Zynq-7000 与 F28377S（修改 D9）

> 日期：2026-11-18。用户确认首批平台为 **Zynq-7000** 和 **F28377S**。
> 本条修改 D9 中所有和 F2837xD 有关的内容；D9 里关于 Zynq-7000 的部分和 D9.5 的设计结论保持不变。

**确认结果**

| 平台 | 型号 | 内核与加速单元 |
|------|------|---------------|
| Xilinx Zynq-7000 | Zynq-7000 系列 | 双核 Cortex-A9 + VFPv3（硬件双精度）+ PL |
| TI C2000 | **TMS320F28377S**（F2837xS 系列） | **单核** C28x + FPU32 + TMU + VCU-II + **一个 CLA** |

**对 D9 的修改**

1. 第一梯队的 C2000 平台由"F2837xD（CPU1 + CLA、CPU2）"改为 **"F2837xS（C28x + CLA）"**。要求不变：每次提交编译（C28x 和 CLA 分别编译），每次发版上板测试和周期数基准。
2. F2837xD 移到**第二梯队**，Kconfig 里保留这个平台选项，等需要时再加入 CI。
3. F28377S 是单核：**只有一份 defconfig**（`configs/f2837xs_defconfig`），没有 CPU2 配置；CLA 使用这份配置。
4. 目录名统一使用 `f2837xs`：`examples/f2837xs/`、`test/pil/f2837xs/`、`benchmark/platform/f2837xs/`、`docs/porting/f2837xs.md`。
5. 参考硬件：以你们现有的 F28377S 板为主；需要对照时可用 TI 的 LAUNCHXL-F28377S LaunchPad（采购前请确认当前供货）。
6. 编译选项和 D9.4 相同：`--abi=eabi --float_support=fpu32 --tmu_support=tmu0 --vcu_support=vcu2`，CLA 为 `--cla_support=cla1`。

**对设计的影响**

- "库实例不跨 CPU 核共享"这条规则仍然保留，但目前只和 Zynq 的双核有关。
- F28377S 上的并行处理采用"C28x + CLA1"架构：典型做法是把电流环这类快速环路放在 CLA 上，C28x 处理慢速环和状态机。因此提供独立编译的 **CLA1 安全子集**（PI、FOC 电流环及配套内联滤波/补偿器）。
- F28377S 的 RAM 容量有限（具体容量以数据手册为准）：查表大小、数据记录器深度等容量参数在 `f2837xs_defconfig` 中取保守值。

---

## D13 公共头文件路径与分层目录（修改 D11）

1. 公共头文件从 `include/` 直接展开。总头文件为 `include/dpck.h`，模块头示例为 `include/L2/ctrl/controller/dpc_pi_f32.h`。以 `include/` 为包含根，写作 `#include "dpck.h"` 或 `#include "L2/ctrl/controller/dpc_pi_f32.h"`。
2. 分层目录统一使用大写 `L0`、`L1`、`L2`、`L3`。同一模块在源码、公共头文件、测试、基准、Python 参考实现及算法文档中的相对路径一致。
3. 构建生成的配置头位于 `generated/L0/core/dpc_autoconf.h`，由 `L0/core/dpc_config.h` 包含。安装和源码导出将配置头放入 `include/L0/core/`。

---

## D14 ARM Cortex-M 移植与 DPCK Studio 交付（v1.5.0）

1. 新增 `PLATFORM_CORTEX_M`（`ARCH_ARMV7M`，后端位于 `port/cortex_m/`），支持 `CORTEX_M_M4F`（STM32G4 / F4 单精度 FPv4-SP）、`CORTEX_M_M7F_DP`（STM32H7 硬件双精度 FPv5-D16）与 `CORTEX_M_M7F_SP`，默认采用内联多项式三角后端与 `.RamFunc` 快速代码段。
2. 提供零命令行桌面向导 **DPCK Studio**（`DPCK_Studio.bat`），面向 TI CCS 12.x、Xilinx Vitis、STM32CubeIDE / CMake / Keil / IAR 与 PC Host 一键导出 100% 自包含、默认 UTF-8 编码的工程包。

---

## D15 算法核心与硬件外设驱动边界（v2.1.0）

> 日期：2026-12-30。完整路线图见 `DPCK_Roadmap_3.0.md`。

1. `include/`、`src/`、`port/`（`L0`–`L3`）**永久保持 100% 零芯片外设寄存器访问的纯算法实现**，仓库顶层不单设全局 `bsp/` 目录，确保核心库边界纯净且同一份控制器代码可在主机仿真、开关级 EDA 联仿及异构 MCU/DSP/SoC 上无修改编译运行。
2. 与电力电子强耦合的硅片级硬件外设驱动（多相锁相载波同步、零毛刺比较装载、波谷静默 ADC 采样与出厂 OTP 修调装载、片内比较器数字滤波与异步 TripZone 硬封波、CPU↔CLA 双序号无锁消息 RAM 交互）**自包含内聚于各真机标杆示例的 `examples/board_*/bsp/` 与 `cmd/` 子目录中**，导出工程时随示例一并打包，零外部 SDK 路径依赖。
3. `examples/board_*` 实战工程在嵌入式目标下可直接链接示例内 `bsp/` 真实寄存器驱动并支持“安全禁波时序自检（裸核心板可运行）”与“带电功率运行”双模式，同时保留主机端 `DPC_BOARD_USE_SIM_PLANT` 闭环仿真自检能力。

---

## D16 开源入库 100% 业务脱敏硬红线（v2.1.0）

1. 凡由实际台架或量产工程提炼反哺至 DPCK 的算法模块、`bsp/` 驱动与 `examples/` 示例，**必须执行 100% 业务脱敏**：严禁出现任何商业产品型号、内部项目代号、PCB 丝印元器件位号、专有传感器料号、外部私有通信协议寄存器表或迭代攻关节点编号。
2. 所有配置参数一律抽象为标准国际单位制物理量或通用电工电子工程术语（如分压衰减比、电流传感器灵敏度 `V/A`、额定功率包络、死区纳秒数）。

---

## D17 赛道聚焦与阶段优先级（v2.1.0 – v3.0.0）

1. `v2.1` 至 `v3.0` 周期内，研发资源**全线聚焦电力电子与储能并网三大主航道（DC-DC、AC-DC、DC-AC）**，目标算力平台聚焦 **TI C2000 全系（F2837xS 及新一代 F28003x / F28004x / F28P65x）** 与 **STM32 数字电源主力（STM32G474 CORDIC / FMAC / HRTIM 及 STM32H7）**。
2. 电机与伺服维持现有模块稳定维护；全仓国际化（English-First / 双语改造）延后至 `v3.1+` 推进，但新增上位机与协议元数据须保持无阻塞的可国际化设计。

---

## D18 双通道统一实时诊断与在线调试底座（v2.1.0 – v3.0.0）

1. 在 `L3/app/common/` 标准化跨平台零停机内存诊断组件 **`MOD_DIAG_MAILBOX`**（全 32 位定宽成员，兼容 C28x 16 位字寻址与 ARM 32 位寻址，采用固定魔数、双序号无锁提交、内存屏障与完整性校验和），原生支持 **C2000 XDS ERTM / STM32 SWD / J-Link RTT 无侵入后台直读**、故障前预触发黑匣子冻结以及 AI 智能体自动化抓波调板。
2. 同时提供轻量非阻塞隔离 **UART/SCI 与 CAN** 帧流传输适配器承载 `dpc_dbg_proto`，两类通道在上位机引擎层统一抽象，共同支撑实时滚动示波、在线无扰热调参与实板在线 FRA 环路扫频。

---

## D19 三线协同开关级仿真与工业 EDA 生态（v2.2.0）

1. **内置零依赖闭环**：在 `sim/` 与虚拟电源实验室中构建拓扑级**逐开关周期（Cycle-by-Cycle Switched）C99 快速求解器**，显式建模载波比较、死区 $C_{\text{oss}}$ 充放电 ZVS 判据、非线性磁饱和 $L(i)$ 及波峰/波谷 ADC 采样混叠。
2. **工业 EDA 联仿导出**：提供一键生成 **QSPICE C-Block DLL**、**PLECS DLL** 与 **MATLAB/Simulink S-Function** 的自动封装导出器。
3. **全量 Python 绑定**：基于 `modules.json` 自动生成覆盖全库模块的 Python 绑定包（支持 `pip install dpck`）。

---

## D20 新一代桌面工作台架构（v3.0.0）

1. 下一代上位机工作台对标 VESC Tool，采用 **`PySide6`（LGPLv3，兼容 Apache-2.0）+ `PyQtGraph`** 构建高性能原生科学桌面端（承载 60 fps 多通道实时滚动示波、FFT 频谱、交互式零极点拖拽 Bode 图与实板在线 FRA 自动重整定闭环）。
2. 严格执行**无头核心引擎（`dpck_tools.engine`）与 Qt 视图层（`dpck_tools.workbench`）彻底解耦**，确保同一核心引擎同时驱动桌面 GUI、CI 自动化回归与 CLI / AI Agent 调板工具。

---

## D21 工业安全合规门禁与生态分发体系（v3.0.0）

1. CI 引入 `cppcheck --addon=misra` 全量 MISRA C:2012 自动扫描门禁与 `-fstack-usage` 静态有界栈深证明，随版本发布各核心平台 WCET 周期与 RAM/Flash 占用账本。
2. 补齐面向 IEC 61508 / UL 1998 的电源功能安全基元（硬件比较器/封波链路开机自检 BIST 模板、双通道采样冗余互校验、控制流签名/心跳监控、参数 CRC 巡检）。
3. Release 流水线同步交付 **Windows 免安装便携工作台 `.exe`**、**PyPI Wheel 包** 与 **Open-CMSIS-Pack（`.pack`）**。
