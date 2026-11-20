# DPCK 编码与注释规范

> 版本：v1.0 日期：2026-11-18
> 依据：`DPCK_Decisions.md`（D1–D11、D13）。Kconfig 文件的编写规则见 `DPCK_Kconfig.md` 第 11 节。本规范与决策记录冲突时，以决策记录为准。
> 用词约定："**必须**" = 违反就不能合入；"**应当**" = 默认遵守，不遵守要在评审时说明理由；"**可以**" = 自行选择。

---

## 1. 适用范围与优先级

- 适用于 `include/`、`src/`、`port/` 下的全部库代码。
- `test/`、`sim/`、`bindings/`、`examples/` 适用第 2–8 章，第 10 章可以放宽（例如测试代码允许 `printf`）。
- 规则优先级：**正确性 > 确定性（实时）> 可读性 > 性能 > 简洁**。性能优化如果牺牲了可读性，必须用注释说明原因并附基准数据。

---

## 2. 文件

### 2.1 格式（必须）

| 项目 | 规则 |
|------|------|
| 编码 | UTF-8 无 BOM |
| 换行 | LF（`.gitattributes` 强制） |
| 缩进 | 4 个空格，不用 Tab |
| 行宽 | ≤ 120 列（中文字符按 2 列计），优先保持结构体成员与尾随注释整齐 |
| 文件末尾 | 以一个换行结束 |
| 格式化 | 提交前使用 `tools/ci/check_code_style.py --fix` 两阶段整理；`--check` 必须通过（见第 14 章） |

### 2.2 文件头模板（必须）

```c
/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file    dpc_pi_f32.h
 * @brief   单精度 PI 控制器（钳位法抗积分饱和）。
 *
 * @details
 *   离散形式（后向欧拉积分）：
 *       u[n] = Kp·e[n] + I[n]
 *       I[n] = I[n-1] + Ki·Ts·e[n]
 *   输出超出限幅时，只允许积分器向"退出饱和"的方向变化（条件积分 / 钳位法），
 *   避免积分饱和导致的大超调。
 *
 *   适用场景：电流环、电压环、速度环等一阶主导对象。
 *   不适用：需要微分作用或高阶补偿的场合，请用 dpc_pid / dpc_2p2z / dpc_3p3z。
 *
 * @par 参考文献
 *   [1] K. J. Åström, T. Hägglund, "Advanced PID Control", ISA, 2006, 第 3.5 节。
 *
 * @copyright Copyright (c) 2026 DPCK contributors
 */
```

如果是生成的文件（f64 等），文件头必须增加：

```c
/* 本文件由 tools/gen_precision.py 根据 dpc_pi_f32.h 自动生成，请勿手工修改。 */
```

### 2.3 头文件结构（必须）

```c
/* SPDX… 与文件头注释 */
#ifndef DPC_PI_F32_H
#define DPC_PI_F32_H

#include "L0/core/dpc_types.h"       /* 只包含真正需要的头文件 */

#ifdef __cplusplus
extern "C" {
#endif

/* ===== 类型定义 ===== */
/* ===== 函数声明 ===== */
/* ===== 内联函数实现 ===== */

#ifdef __cplusplus
}
#endif

#endif /* DPC_PI_F32_H */
```

- 用传统的头文件保护宏，不用 `#pragma once`（不是标准语法）。
- 头文件必须**自包含**：单独 include 也能编译通过（CI 会对每个头文件单独编译检查）。
- 头文件里除了 `static inline` 函数，不允许出现函数或变量的定义。

### 2.4 include 顺序（应当）

1. 本模块自己的头文件（放在 `.c` 文件的第一个，可以顺便检查头文件是否自包含）
2. 标准库头文件
3. `L0/core` 头文件
4. 其他 `dpck` 头文件（从低层到高层）

---

## 3. 命名

决策记录 D1、D2 已经定义了前缀和后缀。本章补充其余规则。

### 3.1 标准动作名（必须按这些词命名，不要自己发明同义词）

| 动作 | 含义 |
|------|------|
| `init` | 根据配置初始化实例：检查参数、离散化、清零状态。返回 `dpc_status_t` |
| `reset` | 只复位状态，不改参数。可以带预置值（用于无扰切换） |
| `run` | 单速率模块执行一拍 |
| `fast_step` / `slow_step` / `bg_step` | L3 多速率模块分别在快速中断、慢速环、后台中执行 |
| `run_immediate` / `precompute` | 两段式计算：立即部分和预算部分 |
| `design` | 纯函数：由物理参数计算离散系数，不涉及实例状态 |
| `set_<参数>` / `get_<参数>` | 运行中修改 / 读取参数 |
| `cmd_<命令>` | L3 面向用户的命令（例如 `cmd_speed`） |

### 3.2 变量

- 小写加下划线：`i_d_ref`、`theta_e`、`w_m`。
- 物理量名称按 D2.4 的约定；**参考值加 `_ref`，反馈值加 `_fb`，前馈加 `_ff`，滤波后的值加 `_flt`**。
- 布尔含义的 `uint16_t` 变量用 `is_` / `has_` / `en_` 开头：`is_saturated`、`en_ff`。
- 局部变量名不能和全局符号或结构体成员重名（`-Wshadow` 会检查）。
- 循环变量可以用 `i`、`k`；其他地方不使用单字母变量名，数学公式里约定俗成的除外（`u`、`e`、`x`），这时必须在注释里对应到公式。

---

## 4. 注释规范（重点）

### 4.1 原则

1. **注释写"为什么"和"依据是什么"，不写"做什么"**。
   - 不好：`i = i + 1; /* i 加 1 */`
   - 好：`k_sat = 0.5f; /* 反算增益取 1/Kp 的 0.5 倍，兼顾退饱和速度和稳定性，见文档 §3.2 */`
2. **注释用中文**，专有名词、公式符号、寄存器名、论文标题可以保留英文。
3. **注释和代码必须一起改**。代码改了注释没改，评审时按缺陷处理。
4. 中文和英文 / 数字之间加一个空格（`单位 [V]`、`取 0.5 倍`），标点用中文全角。
5. 不允许把废弃代码注释掉留在文件里，删掉就行（版本库里有历史记录）。

### 4.2 必须写注释的地方（评审逐项检查）

| # | 位置 | 必须包含的内容 |
|---|------|---------------|
| C1 | 文件头 | 模块作用；算法离散形式；适用 / 不适用场景；参考文献 |
| C2 | 每个公共函数 | Doxygen：功能、每个参数（含单位和范围）、返回值、**调用上下文**、**实时性**、可重入性 |
| C3 | 每个公共结构体及其成员 | 含义、**单位**、**取值范围**、谁来写（用户 / 库内部） |
| C4 | 离散化与系数计算 | 连续域公式 → 离散化方法 → 离散系数的对应关系 |
| C5 | 坐标变换、调制等有多种约定的地方 | 采用的约定（例如：等幅值 Clarke 变换，系数 2/3；d 轴对准转子磁链） |
| C6 | 每个饱和、限幅、抗饱和、保护分支 | 为什么这样处理，触发后的系统行为 |
| C7 | 每个魔数 / 经验常数 | 来源（推导、论文、实测）及适用条件 |
| C8 | 每个有意的类型转换 | 为什么这里转换是安全的（范围、精度） |
| C9 | 每个为性能做的特殊写法 | 优化了什么，基准数据，可读性更好的等价写法 |
| C10 | 每个时序 / 并发相关的假设 | 例如"此变量只在快速中断中写，后台只读，32 位对齐写入是原子的" |
| C11 | 每处 MISRA 偏离 | 偏离编号（第 13 章）和理由 |
| C12 | 每处平台相关代码（只允许在 L0） | 针对哪个平台，为什么不能用通用写法 |

### 4.3 单位与范围的统一写法

```
[V] [A] [Ω] [H] [Wb] [s] [Hz] [rad] [rad/s] [W] [pu] [-]
```

- `[-]` 表示无量纲；`[pu]` 表示标幺值。
- 范围写成区间：`范围 [0, 1]`、`范围 [-π, π)`、`范围 > 0`。
- 合在一起：`/**< 比例增益 [-]，范围 ≥ 0 */`

### 4.4 公共函数注释模板（C2）

```c
/**
 * @brief   PI 控制器执行一拍。
 *
 * @param[in,out] pi   PI 实例，必须已由 dpc_pi_init_f32() 初始化。
 * @param[in]     err  误差 = 参考值 − 反馈值，单位与被控量相同。
 *
 * @return  控制器输出，已限幅到 [out_min, out_max]。
 *
 * @note    调用上下文：任意（通常在快速中断中）。同一实例只能在一个上下文中调用。
 * @note    实时性：无分支循环，常数时间；Cortex-M4F 约 25 周期（基准见 benchmark/）。
 * @note    本函数不检查参数（快速路径），参数合法性由 init 保证；调试版会断言 pi 非空。
 * @warning err 为 NaN 时输出也是 NaN，由应用层在慢速环中检测（见 dpc_isfinite_f32）。
 */
DPC_STATIC_INLINE dpc_f32_t dpc_pi_run_f32(dpc_pi_f32_t *pi, dpc_f32_t err);
```

调用上下文统一用以下几种说法：**快速中断 / 慢速环 / 后台 / 任意 / 仅初始化阶段**。

### 4.5 结构体注释模板（C3）

```c
/** PI 控制器配置（物理域参数，可以定义为 const 放在 Flash）。由用户填写。 */
typedef struct
{
    dpc_f32_t kp;       /**< 比例增益 [-]，范围 ≥ 0 */
    dpc_f32_t ki;       /**< 积分增益 [1/s]（连续域），范围 ≥ 0；为 0 时退化为纯 P 控制 */
    dpc_f32_t ts;       /**< 采样周期 [s]，范围 > 0，必须等于实际调用周期 */
    dpc_f32_t out_min;  /**< 输出下限，单位同输出，必须 < out_max */
    dpc_f32_t out_max;  /**< 输出上限，单位同输出 */
} dpc_pi_cfg_f32_t;

/** PI 控制器实例。成员由库内部维护，用户只读，不要直接修改。 */
typedef struct
{
    dpc_f32_t kp;           /**< 比例增益 [-] */
    dpc_f32_t ki_ts;        /**< 离散积分增益 = ki·ts [-]，init 时预先计算，运行时省去一次乘法 */
    dpc_f32_t out_min;      /**< 输出下限 */
    dpc_f32_t out_max;      /**< 输出上限 */
    dpc_f32_t integ;        /**< 积分器状态 */
    dpc_f32_t out;          /**< 最近一次输出 */
    uint16_t  is_saturated; /**< 1 表示上一拍输出处于限幅状态 */
} dpc_pi_f32_t;
```

### 4.6 算法步骤注释（C4、C5、C6）

```c
/*
 * 零序注入式 SVPWM（min-max 法）：
 *   v_offset = −(max(va, vb, vc) + min(va, vb, vc)) / 2
 *   把 v_offset 加到三相上，结果与七段式 SVPWM 的矢量作用时间完全等效，
 *   但不需要判断扇区、不需要三角函数，计算量约为扇区法的一半。
 *   线性调制区上限：|V_ref| ≤ Vdc/√3。
 * 参考：[2] 第 4.3 节。
 */
```

```c
if (u > pi->out_max)
{
    /*
     * 输出上饱和：只有误差为负（会把输出往下拉）时才更新积分器。
     * 如果误差为正时还继续积分，积分器会越积越大，退出饱和时产生大超调。
     */
    ...
}
```

### 4.7 类型转换、性能、并发注释（C8、C9、C10）

```c
/* C8：duty 已限幅到 [0, 1]，乘以周期计数（≤ 65535）后不会超出 uint16_t 范围 */
cmp = (uint16_t)(duty * (dpc_f32_t)period);

/* C9：用预先算好的 1/Vdc 代替除法。M4F 上 VDIV 需要 14 周期，VMUL 只要 1 周期 */
m = v_ref * pi->inv_vdc;

/* C10：pending 只在后台置 1、只在快速中断清 0；uint16_t 对齐访问在所有目标平台上都是原子的 */
```

### 4.8 待办与已知问题标记（应当）

```c
/* TODO(张三, 2026-12-01): 支持输出限幅在线变化时的无扰处理。#123 */
/* FIXME(李四): 低于 5% 额定转速时角度估计有 ±8° 误差，见 issue #145。 */
```

`TODO` 和 `FIXME` 必须写负责人和 issue 编号，发版前清点。

---

## 5. 类型与数值

### 5.1 整数（必须）

- API 和结构体里只用 `<stdint.h>` 定宽类型和库定义的类型。不用裸的 `int`、`long`、`char`、`short`。
- **不使用 `int8_t` / `uint8_t`**（C2000 没有 8 位类型）；结构体成员里不用 `bool`、`enum` 存数据，用 `uint16_t` / `int16_t`。
- 有符号整数不能溢出（溢出是未定义行为）。定点运算一律使用 `dpc_fixed` 里的饱和运算函数。
- 负数右移的结果由编译器决定（实现定义），定点代码必须用 `DPC_ASR32()` 等 port 层函数。
- 不要用 `sizeof` 计算"字节数"（C2000 上 `sizeof(int16_t) == 1`）。

### 5.2 浮点（必须）

| 规则 | 原因 |
|------|------|
| f32 代码里的所有字面量带 `f`，格式统一为 `1.0f`、`2.5e-3f`（必须有小数点和小数部分） | 避免隐式提升为 double；生成器需要固定格式（D3.3） |
| f32 代码里不出现 `double` 和不带 `f` 的浮点字面量 | `-Wdouble-promotion` 会检查 |
| 不直接调用 `<math.h>`，一律通过 `dpc_math` 封装 | 后端可替换；生成器可转换（D3.3） |
| 不用 `==` / `!=` 比较浮点数 | `-Wfloat-equal` 会检查。确实需要判断零时用 `dpc_abs_f32(x) < DPC_EPS_F32` 并注释 |
| 运行函数里不做除法，用 init 里预先算好的倒数 | 性能，也避免除零 |
| 必须做的运行时除法、开方、反三角函数要有保护：除数下限、开方前钳到 ≥ 0、asin/acos 输入钳到 [-1, 1]、`atan2(0, 0)` 定义为返回 0 | 避免产生 NaN |
| 角度每拍取模 | 防止精度随时间退化 |
| 会衰减到零的状态（IIR 滤波器、观测器、积分器泄放）在更新后做非正规数保护：绝对值小于 `DPC_TINY_F32` 时置 0（受 Kconfig 开关控制） | C28x 把非正规数当 0，A9 和 x86 按 IEEE 处理，不保护会导致各平台结果不一致，x86 上还会非常慢 |
| 不使用 `-ffast-math`、`-ffinite-math-only` | 会让 NaN 检测失效；可以使用 `-fno-math-errno`（不影响 IEEE 语义，让 `sqrtf` 直接用硬件指令） |

### 5.3 NaN 安全的最后一道防线（必须）

L1/L2 的快速路径不处理 NaN（为了性能）。但是 **L3 交给 BSP 的输出（占空比、移相、周期）必须经过 NaN 安全的限幅** `dpc_sat_nan_safe_f32()`：输入是 NaN 时输出预设的安全值，并置故障位。这样即使某个观测器发散，也不会把非法值写进 PWM 寄存器。

---

## 6. 函数与接口设计

| 规则 | 级别 |
|------|------|
| 函数长度 ≤ 80 行（不含注释和空行）；圈复杂度 ≤ 10；嵌套 ≤ 4 层（CI 用 lizard 检查） | 必须 |
| 参数 ≤ 5 个，多了就用结构体传 | 应当 |
| 输入用值或 `const` 指针；输出用指针参数；标量结果用返回值 | 必须 |
| 不返回结构体（为了 CLA 兼容和 ABI 一致性） | 必须 |
| 函数没有隐藏的副作用：除了参数指向的实例和输出，不修改其他任何东西 | 必须 |
| 不用全局变量，不用函数内 `static` 变量（只读的 `static const` 查表除外） | 必须 |
| 配置结构体（物理参数）和实例结构体（离散系数 + 状态）分开 | 必须 |
| `init` 检查全部参数，非法时返回错误码，**并且把实例置于安全状态**（输出为 0 或下限） | 必须 |
| `run` 类函数不检查参数，只在调试版用 `DPC_ASSERT` 检查指针 | 必须 |
| 热点函数用 `DPC_STATIC_INLINE` 写在头文件里；其他函数放在 `.c` 里 | 应当 |
| 指针参数在不会别名时加 `DPC_RESTRICT`，并在注释里说明 | 可以 |
| 一个 `.c` 文件只放一个模块的一种精度 | 必须 |

---

## 7. 控制流与表达式（必须）

- `if`、`else`、`for`、`while`、`do` 的语句体必须带大括号，哪怕只有一行。
- `if … else if …` 链必须以 `else` 结尾（哪怕里面只有注释）。
- `switch` 必须有 `default`；每个 `case` 以 `break` 结束，确实需要贯穿时必须注释说明。
- 循环必须有固定上限，不依赖输入数据决定次数。
- 禁止：`goto`、递归、`setjmp/longjmp`、可变参数函数、逗号运算符。
- 赋值不放在条件表达式里（`if ((x = f()) != 0)` 不允许）。
- 运算符优先级不明显的地方加括号。
- 自增 / 自减不和其他运算混在一个表达式里。

---

## 8. 预处理器（必须）

- 宏只用于：常量、配置开关、编译器抽象（L0）。**算法逻辑不允许写成函数式宏**，用 `static inline`。
- 宏参数和整个宏体都要加括号。
- **所有 `DPC_CFG_` 宏都由 Kconfig 生成**，库代码里不能自己定义或修改 `DPC_CFG_` 宏；需要配置的东西一律加 Kconfig 选项。
- 库代码通过 `L0/core/dpc_config.h` 访问生成配置。
- 配置宏的取值只能是 0 或 1（或者明确的数值 / 字符串），判断时用 `#if DPC_CFG_X`，不用 `#ifdef`；配合 `-Wundef`，拼错宏名会直接报错。
- 平台条件编译（`#if defined(__TMS320C28XX__)` 之类）**只允许出现在 L0**。
- 不使用 `#` 和 `##` 运算符（L0 的编译器抽象除外，需登记偏离）。

---

## 9. 内存、状态与初始化（必须）

- 不使用 `malloc`、`free` 等动态内存。所有实例由用户静态分配。
- `init` 必须对实例的**每一个成员**显式赋值，不依赖 `.bss` 清零或调用前的状态。
- 查表数据定义为 `static const`，在文件头注明生成方式（工具和参数）。
- 栈使用：单个函数的局部变量 ≤ 128 字节；CI 用 `-fstack-usage` 统计，超出要说明理由。
- 不对结构体做 `memcmp`（填充字节内容不确定）。

---

## 10. 并发与实时（必须）

- **一个实例只属于一个执行上下文**。跨上下文修改参数必须通过 `dpc_param_shadow` 机制（架构规划 3.3 节）。
- 库代码里**不使用 `volatile`**。`volatile` 是 BSP 的职责（外设寄存器、与中断共享的变量）。
- 库代码里不开关中断，不调用任何操作系统接口。
- 依赖原子性的地方（例如影子参数的标志位）只用 16 位或 32 位的对齐变量，并按 C10 写注释。
- **原子不等于有序**：凡是"先写数据、再置标志"或"先读标志、再读数据"的地方，中间必须调用 `DPC_MEM_BARRIER()`。Cortex-A9 是弱序内存模型，编译器也会重排普通变量的读写，缺了屏障的代码在 F2837x 上可能"碰巧"正常，到 Zynq 上就会偶发出错。
- **库的实例不跨 CPU 核共享**。核间数据交换由 BSP 通过 IPC / 共享内存完成，库代码里不处理 Cache 维护。
- 快速中断里执行的函数不能有和数据相关的循环次数，执行时间必须是常数或者有明确上界。
- 每个 L3 模块在文档里列出各个函数的调用上下文和最高调用频率。

---

## 11. 错误处理与鲁棒性（必须）

- 状态码 `dpc_status_t`：`DPC_OK`（0）、`DPC_ERR_PARAM`、`DPC_ERR_RANGE`、`DPC_ERR_STATE`、`DPC_ERR_NUMERIC`（负数）。
- 返回状态码的函数，调用方必须检查返回值（库内部调用也一样）。
- `DPC_ASSERT` 分三级（`DPC_CFG_ASSERT_LEVEL`）：0 = 不检查；1 = 调用用户回调 `dpc_assert_failed(file, line)`；2 = 回调后死循环（用于调试）。**断言只用来捕捉编程错误，不能替代运行时保护。**
- 所有积分器都必须有限幅；所有观测器都必须有发散检测和复位接口。
- 输出到下一级之前一律限幅。

---

## 12. 评审清单（每个合并请求逐项确认）

**功能与数值**
- [ ] 算法和设计文档一致；离散化方法和系数计算有注释（C4）
- [ ] 所有积分器有限幅，饱和分支有注释（C6）
- [ ] 运行函数里没有除法 / 没有未保护的开方、反三角函数
- [ ] 角度有取模；长时间累加考虑了精度
- [ ] L3 输出经过 NaN 安全限幅

**接口与命名**
- [ ] 命名、前缀、后缀符合 D1/D2 和第 3 章
- [ ] 公共 API 的 Doxygen 注释完整：单位、范围、调用上下文、实时性（C2、C3）
- [ ] `init` 检查了全部参数，失败时实例处于安全状态

**可移植性**
- [ ] 没有 8 位类型、`bool`/`enum` 成员、`sizeof` 字节假设
- [ ] f32 代码符合"可生成规则"（D3.3）；f64 文件已重新生成
- [ ] 平台相关代码只在 L0
- [ ] 新模块有 Kconfig 选项和中文 help；`select` 依赖完整；没有自定义 `DPC_CFG_` 宏
- [ ] 跨上下文共享的数据使用了 `DPC_MEM_BARRIER()`

**质量**
- [ ] 全工具链零警告；静态分析零告警或已登记偏离
- [ ] 单元测试、黄金向量、边界测试、长时间运行测试已添加并通过
- [ ] 覆盖率达标（D8）
- [ ] 热点函数有基准数据，没有性能回退
- [ ] 注释和代码一致，没有注释掉的代码，`TODO` 有负责人和 issue

---

## 13. MISRA C:2012 偏离清单（初版）

| 编号 | 规则 | 类别 | 偏离内容 | 理由与风险控制 |
|------|------|------|---------|---------------|
| DEV-01 | Dir 4.11 | Required | `run` 类函数不检查传入参数的合法性 | 快速路径的性能要求。风险控制：`init` 完整检查参数；调试版断言；L3 输出 NaN 安全限幅 |
| DEV-02 | Rule 15.5 | Advisory | `init` 函数在参数检查失败时提前返回 | 提前返回比层层嵌套更清晰。限制：只允许在函数开头的参数检查部分使用 |
| DEV-03 | Dir 4.9 | Advisory | L0 编译器抽象层使用函数式宏（`DPC_LIKELY` 等） | 编译器扩展无法用函数实现。限制：只在 `dpc_compiler.h` 中 |
| DEV-04 | Rule 1.2 | Advisory | L0 使用编译器扩展（`__attribute__`、`#pragma`、内联函数） | 段放置、强制内联、硬件指令必需。限制：只在 `port/` 和 `dpc_compiler.h` 中 |
| DEV-05 | Rule 2.5 | Advisory | 公共头文件和配置模板里定义了库内部未使用的宏 | 这些宏是给用户用的常量和配置项 |

新增偏离必须提交到本表并经评审通过，代码里在偏离处注释 `/* MISRA 偏离 DEV-xx：理由 */`。

> 说明：TI C2000 编译器自带的 MISRA 检查选项只支持 MISRA-C:2004，不作为本项目的合规依据；以 cppcheck MISRA 插件（及以后可能引入的商业工具）的结果为准。

---

## 14. 工具配置要点

### 14.1 clang-format（要点）

```yaml
BasedOnStyle: LLVM
IndentWidth: 4
UseTab: Never
ColumnLimit: 120               # 兼顾字段注释对齐与可读性
BreakBeforeBraces: Custom
BraceWrapping:
  AfterClass: true
  AfterControlStatement: Always
  AfterEnum: true
  AfterFunction: true
  AfterNamespace: true
  AfterStruct: true
  AfterUnion: true
  AfterExternBlock: false       # extern "C" 的大括号不单独换行
  BeforeElse: true             # 保持 Allman 风格的 else 独立行
  BeforeCatch: true
  BeforeWhile: true
IndentExternBlock: false       # 公共接口不额外缩进一级
PointerAlignment: Right          # dpc_f32_t *p
AlignConsecutiveDeclarations: true
AlignConsecutiveAssignments: true
AlignTrailingComments: true
ReflowComments: true           # Doxygen 多行注释缩进一致
AllowShortIfStatementsOnASingleLine: Never
AllowShortFunctionsOnASingleLine: None
SortIncludes: Never              # include 顺序按 2.4 节手工维护
```

**结构体尾随注释统一规范：** 同一个头文件中，所有成员声明的 `/**< ... */` 起始列一致，取该文件最长成员声明后至少一个空格的位置。例如 `dpc_2p2z_cfg_f32_t` 与 `dpc_2p2z_f32_t` 两个结构体共用一条注释起始线，而不是分别对齐。不跨文件强行使用固定列，以免短结构体出现大片空格。所有排版必须保持 120 显示列内。

`clang-format` 本身只会在连续声明组中对齐注释，因此不能仅运行 `clang-format -i`。标准命令为 `python tools/ci/check_code_style.py --fix`：先格式化手写 C/C++/CLA 代码，再跨结构体对齐 `/**<`，最后重新生成 f64 镜像（不手改生成文件）。提交前运行 `python tools/ci/check_code_style.py --check` 和 `python -m unittest discover -s tools/ci -p 'test_code_style.py'`；CI 同样执行这两项检查。需要严格核对本地 clang-format 结果时，可额外传 `--verify-formatter --clang-format <路径>`。

### 14.2 编译选项

| 工具链 | 选项 |
|--------|------|
| Zynq-7000（arm-none-eabi-gcc） | 在 GCC 选项基础上加 `-mcpu=cortex-a9 -mfpu=vfpv3 -mfloat-abi=hard`；不用 NEON |
| GCC / Clang | `-std=c99 -pedantic-errors -Wall -Wextra -Werror -Wconversion -Wsign-conversion -Wdouble-promotion -Wfloat-equal -Wshadow -Wundef -Wcast-qual -Wcast-align -Wstrict-prototypes -Wmissing-prototypes -Wpointer-arith -Wswitch-default -Wvla -fno-common -fno-math-errno -ffunction-sections -fdata-sections`；主机测试另加 `-fsanitize=address,undefined` |
| MSVC | `/std:c11 /W4 /WX /utf-8` |
| TI C2000（F2837x） | C28x：`--abi=eabi --float_support=fpu32 --tmu_support=tmu0 --vcu_support=vcu2`；CLA：`--cla_support=cla1`；把警告当错误处理（`--emit_warnings_as_errors`）、开启详细诊断；具体选项以所用 CGT 版本手册为准 |
| IAR / armclang | 最高警告级别 + 警告即错误；具体选项在接入第三梯队时确定 |

### 14.3 CI 中的检查脚本

| 脚本 | 作用 |
|------|------|
| `tools/ci/check_layering.py` | 分层依赖规则（架构规划 2.2 节） |
| `tools/ci/check_headers.sh` | 每个公共头文件单独编译（自包含）；以 C++ 模式编译（C++ 兼容性） |
| `tools/ci/check_gen.py` | 重新生成 f64 文件并与仓库比对（D3.1） |
| `tools/ci/check_comments.py` | 检查公共 API 是否有 `@brief`、`@param`，以及调用上下文 `@note`；结构体成员是否有 `/**<` 注释 |
| `tools/ci/check_encoding.sh` | UTF-8 无 BOM、LF、中文没有出现在非注释部分 |
| `lizard` | 函数长度、圈复杂度 |
