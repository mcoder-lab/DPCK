# DPCK（Digital Power Conversion Kit）跨平台 C 算法库 —— 总体架构规划

> 版本：v0.3（规划稿） 日期：2026-11-18
> 配套文档：[`DPCK_Decisions.md`](DPCK_Decisions.md)（设计决策记录）、[`DPCK_Coding_Standard.md`](DPCK_Coding_Standard.md)（编码与注释规范）、[`DPCK_Kconfig.md`](DPCK_Kconfig.md)（Kconfig 配置体系）。**命名、数值类型、平台、许可证等以决策记录为准**；本文与之冲突时，以决策记录为准。
> 适用范围：数字电源（DC-DC / AC-DC / DC-AC）与电机控制（PMSM / BLDC / ACIM）实时控制算法

---

## 0. 结论速览

你原来的规划是 **"通用基础算法层 + 应用层（电源拓扑 / 电机）"两层**。方向是对的，但按两层直接开工，后面多半要返工。主要问题有五个：

| # | 问题 | 后果 | 调整 |
|---|------|------|------|
| 1 | 没有**平台移植层** | "跨平台"做不到：C2000 的 TMU/CLA、STM32 的 CORDIC/FMAC、Cortex-M 的 CMSIS-DSP、M0 无 FPU 这些差异会散落在算法里 | 增加 **L0 Port 层** |
| 2 | 基础层和应用层之间缺一层**电力电子通用组件** | SVPWM、PLL、PR 控制、死区补偿、RMS/功率计算这些，电源和电机都要用；放基础层太"专"，放应用层又会导致电源和电机互相依赖或重复实现 | 拆出 **L2 控制与电力电子组件层** |
| 3 | 应用层没区分"算法"和"运行框架" | 状态机、软启动、故障管理、多速率调度和控制律混在一起，没法复用，也没法单测 | 应用层内部分成 **控制核心 + 运行框架 + 硬件适配接口** 三块 |
| 4 | 没有**验证体系**（被控对象模型、SIL、仿真工具绑定） | 控制算法"能编译"和"能闭环"差得很远；没有仿真环境，所有验证都得上板子，效率低、风险高 | 增加 `sim/`（被控对象模型）+ `bindings/`（PLECS / Simulink / Python）+ 黄金向量测试 |
| 5 | 没有**离线工具链** | 补偿器离散化、查表生成、参数计算如果放在 MCU 上做，代码大还难验证 | 增加 Python 工具包 `dpck_tools` |

调整后的结构是 **四层 + 两个支撑体系**：

```
L3  应用层          电源拓扑应用   |   电机应用
L2  组件层          控制器 / 调制 / PLL / 测量 / 保护 / 观测 / FRA
L1  基础算法层      数学 / 定点 / 滤波 / 变换 / 插值 / 小矩阵
L0  移植层          类型 / 编译器抽象 / 硬件加速后端
──────────────────────────────────────────────
支撑：离线工具链（Python）  |  验证体系（单测 / 黄金向量 / SIL / PIL / 仿真绑定）
```

另外有一条开发策略上的建议：**不要一层一层地"铺满"再往上做**。应当先打通"一个电机应用 + 一个电源应用"的**纵向切片**，每层只做这两个应用需要的最小集合，上板闭环验证后再横向扩展（见第 11 节）。

---

## 1. 设计目标与约束

### 1.1 目标

1. **跨平台**：同一份源码能在以下平台编译运行，并且在有硬件加速时自动用上。**首批平台是 Xilinx Zynq-7000（双核 Cortex-A9）和 TI F28377S（F2837xS，单核 C28x + CLA）**（决策记录 D9、D12），其余平台按梯队逐步加入：
   - Xilinx Zynq-7000（Cortex-A9 + VFPv3 双精度）；以后可扩展到 Zynq UltraScale+（Cortex-A53 / R5F）
   - TI C2000（F2837x：C28x + FPU32 + TMU + CLA；以及 F28003x、F28P65x 等）
   - ARM Cortex-M0/M0+（无 FPU）、M3、M4F/M7（单/双精度 FPU）、M33、M55/M85（Helium）
   - RISC-V（RV32IMF/IMAC，例如 GD32V、CH32V、ESP32-C 系列）
   - 其他：Infineon AURIX TriCore、Renesas RX/RA（第二优先级）
   - PC 主机（x86-64 / ARM64，Windows / Linux / macOS）：用于单测、仿真和工具绑定
2. **实时确定性**：快速环路代码没有动态内存、递归、阻塞调用，分支要少，WCET 可以测量。
3. **硬件无关**：算法不访问任何外设寄存器。输入是物理量（或标幺值），输出是归一化命令（占空比 0~1、移相角、开关周期），由用户的 BSP 转换成寄存器值。
4. **可验证**：每个算法都有参考模型（Python）和黄金向量；每个应用都有闭环仿真用例。
5. **按需裁剪**：一个算法一个 `.c` 文件，配合链接器段回收，用不到的代码不占 Flash。

### 1.2 非目标（明确不做）

- 不做外设驱动 / HAL（ADC、PWM、ePWM、HRTIM 等的配置），只在 `examples/` 里提供参考 BSP 适配代码。
- 不做 RTOS 绑定。库本身不知道有没有操作系统。
- 不做通信协议栈（CAN、Modbus、PMBus 等）。参数接口留好，协议由上层自己实现。
- 不做 Zynq PL 侧的 IP（PWM 发生器、ADC 接口、硬件保护）。这些建议单独建一个仓库；库只约定和它们交换的是归一化的输入输出。
- 暂不做 Vitis HLS 综合。不过库的编码规则（无递归、无动态内存、循环有固定上限）本身就对 HLS 友好，以后如果要把某些高速环路放到 PL 里，可以评估 L1/L2 的部分模块直接用 HLS 综合（P2 探索项）。

---

## 2. 总体架构

### 2.1 分层与依赖

```
┌──────────────────────────────────────────────────────────────────────┐
│  L3 应用层  L3/app                                                    │
│  ┌──────────────────────────────┐  ┌──────────────────────────────┐  │
│  │ power/  电源拓扑应用           │  │ motor/  电机应用              │  │
│  │  dcdc  acdc  dcac  energy     │  │  foc  sensor  sensorless     │  │
│  │                               │  │  sixstep  acim  ident  motion│  │
│  └──────────────────────────────┘  └──────────────────────────────┘  │
│  ┌────────────────────────────────────────────────────────────────┐  │
│  │ app/common  运行框架：状态机 / 时序 / 故障管理 / 参数影子 / 多速率  │  │
│  └────────────────────────────────────────────────────────────────┘  │
├──────────────────────────────────────────────────────────────────────┤
│  L2 控制与电力电子组件层  L2/ctrl  L2/pe                               │
│   控制器  参考生成  PLL/同步  调制  测量分析  观测器  保护原语  FRA/辨识    │
├──────────────────────────────────────────────────────────────────────┤
│  L1 基础算法层  L1/math  L1/dsp                                        │
│   快速数学  定点运算  滤波器  坐标变换  插值/查表  小矩阵  统计            │
├──────────────────────────────────────────────────────────────────────┤
│  L0 移植层  L0/core  port/                                            │
│   类型  编译器抽象  断言  状态码  配置   后端：generic/CMSIS/TMU/CORDIC  │
└──────────────────────────────────────────────────────────────────────┘
   支撑（不进目标代码）：tools/（Python） sim/（被控对象模型） bindings/ test/ benchmark/
```

### 2.2 依赖规则（写进 CI 检查）

1. **只能向下依赖**：L3 → L2 → L1 → L0，禁止反向依赖。
2. **同层不横向依赖**：`app/power` 和 `app/motor` 之间不能互相 include。如果两边都需要，就下沉到 L2。
   - 典型例子：三相逆变器的 SVPWM、死区补偿、dq 电流环（并网逆变器和电机 FOC 都用）→ 放在 L2 `pe/modulation`、`ctrl/` 里。
3. **L1 不出现电力电子概念**：L1 里不能出现"占空比""扇区""相电流"这类词，保证它是纯粹的数学 / DSP 库，对其他领域也有用。
4. **L0 是唯一允许出现 `#if defined(平台宏)` 的地方**，算法源码里不写平台条件编译。

可以用一个简单脚本扫 `#include` 关系做依赖检查，放进 CI。

---

## 3. 横切设计决策（必须在写第一行算法代码之前定下来）

### 3.1 数值类型策略

这是影响最大、最难事后修改的决策。

| 方案 | 优点 | 缺点 |
|------|------|------|
| A. 只做 float32 | 代码最清晰，开发最快；现在主流电源 / 电机 MCU 基本都带 FPU | M0/M0+、部分 RISC-V 用不了 |
| B. 宏 DSL，一份源码同时编出浮点和定点（类似 IQmath 的 `_IQmpy`） | 一份代码 | 可读性差；定点的缩放和溢出分析没法真正"通用"，最后到处是特例 |
| C. **float32 为主线 + 关键内核单独提供 Q31/Q15 版本**（类似 CMSIS-DSP 的 `_f32/_q31/_q15` 后缀） | 两种实现各自最优；定点只覆盖确实需要的部分 | 关键内核维护两份 |

**推荐方案 C**，分阶段推进：

- **v1：只做 `f32`**。全部 API 带 `_f32` 后缀，为以后加定点版本留好命名空间。
- **v2：给热点内核补 `_q31`/`_q15`**：PI、2P2Z/3P3Z、Clarke/Park、SVPWM、sin/cos、一阶低通、biquad。目标平台是 M0/M0+ 和无 FPU 的 RISC-V。
- **`f64`**：f32 源码按"可生成"规则编写，L1/L2 的 `_f64` 版本由工具从 f32 源码自动生成（详见决策记录 D3）。C2000 只支持 EABI（`double` 为 64 位），不支持 COFF。

**单位约定**

- L1/L2 不关心单位（输入什么就算什么）。
- L3 浮点 API **统一用国际单位制**（V、A、rad、rad/s、s），角度用弧度，电角度和机械角度在命名上显式区分（`theta_e` / `theta_m`）。
- L3 定点 API 统一用**标幺值**，标幺基值（`v_base`、`i_base`、`w_base`）放在应用配置里。

**浮点编码规则**

- 所有字面量带 `f` 后缀（`0.5f`）；打开 `-Wdouble-promotion`，杜绝隐式提升到 `double`（在 M4F 上会掉进软件双精度库，一次乘法就要几十到上百个周期）。
- 不用 `-ffast-math` 作为正确性前提（它会让 NaN/Inf 检查失效）。如果为了性能打开，必须单独跑一遍回归测试。
- 不对浮点数做 `==` 比较。

### 3.2 对象模型与 API 规范

**统一模式：配置结构体 + 实例结构体 + init/reset/run**

```c
/* 配置：物理域参数，可以放 const 存 Flash */
typedef struct {
    dpc_f32_t kp;          /* 比例增益 */
    dpc_f32_t ki;          /* 积分增益，单位 1/s（连续域） */
    dpc_f32_t ts;          /* 采样周期 s */
    dpc_f32_t out_min;
    dpc_f32_t out_max;
} dpc_pi_cfg_f32_t;

/* 实例：离散化后的系数 + 状态，放 RAM */
typedef struct {
    dpc_f32_t kp;
    dpc_f32_t ki_ts;       /* init 时预先算好 ki*ts */
    dpc_f32_t out_min, out_max;
    dpc_f32_t integ;       /* 状态 */
    dpc_f32_t out;
    uint16_t is_saturated; /* 饱和标志，不用 bool/enum 存，避免结构体大小随编译器变化 */
} dpc_pi_f32_t;

dpc_status_t dpc_pi_init_f32 (dpc_pi_f32_t *pi, const dpc_pi_cfg_f32_t *cfg);
void          dpc_pi_reset_f32(dpc_pi_f32_t *pi, dpc_f32_t preset);   /* 支持无扰切换 */
DPC_STATIC_INLINE dpc_f32_t dpc_pi_run_f32(dpc_pi_f32_t *pi, dpc_f32_t err);
```

规则：

1. **"设计参数 → init 时离散化 → 运行时只用离散系数"**。运行函数里不出现除法、`ts` 和三角函数（能预算的都预算）。
2. **所有状态都在实例结构体里**，不使用全局变量和函数内 `static` 变量，天然可重入、支持多实例（多相交错、双电机）。
3. **参数检查放在 `init`/`set_*`**，`run` 里不检查（快速路径零开销），只在调试版用 `DPC_ASSERT`。
4. **热点函数用 `static inline` 写在头文件里**（方便在中断里内联），其他函数放 `.c`。
5. 命名格式：函数 `dpc_<模块>_<动作>_<精度后缀>`，类型 `dpc_<模块>[_<子名>]_<精度后缀>_t`，宏 `DPC_` 前缀（详见决策记录 D1、D2）。
6. 结构体成员里不用 `enum`、`bool`、`uint8_t` 存数据（C2000 没有 8 位类型，`enum` 的大小也随编译器变化），统一用 `int16_t/uint16_t` 及以上。
7. 返回码 `dpc_status_t` 只用于 init/配置类函数；运行函数返回计算结果，异常通过实例里的标志位反映。

**降低采样到输出的延时：两段式计算**

对 2P2Z/3P3Z 这类高阶补偿器，提供 `_run_immediate()` + `_run_precompute()` 两段式接口：ADC 中断里只算 `b0·e[n] + 预算部分`，马上写 PWM；剩下的部分放在写完 PWM 之后算。数字电源对环路延时非常敏感，这一点直接影响相位裕度。

### 3.3 实时性与多速率

应用层的算法统一拆成三个速率的入口：

| 入口 | 典型频率 | 内容 |
|------|---------|------|
| `*_fast_step()` | 10–200 kHz（PWM / ADC 中断） | 电流环、电压内环、调制、快速保护 |
| `*_slow_step()` | 1–10 kHz | 速度环、外电压环、PLL 慢速部分、弱磁、降额 |
| `*_bg_step()` | 10–100 Hz / 后台 | 状态机、参数更新、温度处理、统计 |

库不负责调度，只要求用户在对应的上下文里调用。每个应用在文档里写清楚"哪个函数必须在哪个上下文调用"。

**跨上下文的参数更新（参数影子机制）**

后台修改 PI 增益的同时中断正在用它，就会产生撕裂读。提供 `app/common/dpc_param_shadow`：

- 后台写影子副本 → **内存屏障** → 置"待更新"标志；
- 快速中断在本拍开始时读标志 → **内存屏障** → 读影子副本并换入；
- 16/32 位对齐的标志读写在所有目标平台上都是原子的，不需要关中断；
- **但原子不等于有序**：编译器可能重排普通变量的读写，Cortex-A9 的内存模型也是弱序的。所以必须用 port 层提供的 `DPC_MEM_BARRIER()`（Cortex-A9 上是 `dmb` 指令加编译器屏障；C28x 上按 TI 手册实现，至少是编译器屏障）保证"先写完数据、再置标志"。
- **库的实例不跨 CPU 核共享**。Zynq 的 CPU0/CPU1 之间（以及以后的双核 C2000）交换数据，由用户通过 IPC / 共享内存自行完成（涉及 Cache 一致性，属于 BSP 的职责），库只负责同一个核内中断和后台之间的参数更新。

### 3.4 内存与代码段

- 不使用 `malloc`。所有实例由用户静态分配。
- 查表（sin、MTPA、NTC 等）用 `const`，可以放 Flash。表的大小通过 Kconfig 配置。
- 用 `DPC_RAMFUNC` 标记建议放快速存储器执行的函数，用 `DPC_FASTDATA` 标记建议放快速 RAM 的数据，段名都在 Kconfig 里配置：
  - F2837x：`.TI.ramfunc`（启动时从 Flash 拷到 RAM 运行；200 MHz 下 Flash 有等待周期）；
  - Zynq-7000：`.dpc_fast_text` / `.dpc_fast_data`，由用户的链接脚本放到 OCM（片上 256 KB SRAM），避免 DDR 访问和 Cache 缺失带来的执行时间抖动。
- 构建时开启 `-ffunction-sections -fdata-sections` + `--gc-sections`（C2000 有对应选项），保证没用到的代码不占空间。

### 3.5 错误与数值鲁棒性

- 所有积分器都有限幅和抗饱和（钳位法 / 反算法可选）。
- 观测器、PLL 有 NaN/Inf 检测接口（`dpc_isfinite_f32`），应用层在慢速环里检查，出现异常就复位并报故障。
- 角度积分器每拍都做取模（保持在 [0, 2π) 或 [-π, π)），避免浮点精度随时间退化。
- 长时间累加（电能、库仑计数）用"小累加器 + 定期转存到大累加器"或 Kahan 求和。
- **非正规数（denormal）保护**：C28x FPU32 会把非正规数直接当 0 处理，而主机 x86 和 Cortex-A9 VFP 会按 IEEE 处理（x86 上处理非正规数还非常慢）。所以同一个 IIR 滤波器，衰减到极小值时各平台行为不同。规定：滤波器、观测器的状态在每拍更新时，绝对值小于 `DPC_TINY_F32` 的直接置 0（Kconfig 可关闭），保证各平台结果一致，主机测试也不会变慢。

### 3.6 跨平台差异清单（移植层要处理的点）

| 差异 | 涉及平台 | 处理方式 |
|------|---------|---------|
| `char`/最小可寻址单元是 16 位，没有 `int8_t/uint8_t` | C2000 | 禁止在库里使用 8 位类型；`sizeof` 不当字节数用 |
| `int` 宽度不同：C28x 上 16 位，CLA 上 32 位，Cortex-A9 上 32 位 | F2837x CPU 与 CLA、Zynq | 库里不用裸 `int`；CPU 与 CLA 共享的结构体只用定宽类型并静态断言大小 |
| 只有单精度 FPU，没有 FPU64 | F2837x | f64 软件模拟，Kconfig 默认关闭，开启时提示禁止在中断中使用 |
| 有硬件双精度（VFPv3） | Zynq-7000 | f64 可在快速环路中使用；编译选项 `-mfpu=vfpv3 -mfloat-abi=hard` |
| 弱序内存模型、双核 | Zynq-7000 | 参数影子机制使用 `DPC_MEM_BARRIER()`；库实例不跨核共享 |
| Cache 与 DDR 带来的执行时间抖动 | Zynq-7000 | 热点代码和数据放 OCM（`DPC_RAMFUNC` / `DPC_FASTDATA`）；用 PMU 周期计数器测量最坏情况 |
| 中断中使用浮点 | Zynq-7000 | 必须确认 BSP 的中断入口保存了 VFP/NEON 寄存器；FreeRTOS 下使用浮点的任务要调用 `portTASK_USES_FLOATING_POINT()` |
| 软件响应慢于 MCU 比较器 | Zynq-7000 | 硬件快速过流保护必须在 PL 侧实现，软件保护只是第二道防线 |
| `double` 是 32 位 | C2000 COFF | 不支持 COFF，只支持 EABI；`dpc_types.h` 里静态断言 `sizeof(double)` 为 8 字节 |
| 三角 / 除法 / 开方硬件加速 | C2000 TMU（`__sin`、`__cos`、`__atan2`、`__sqrt`、`__divf32`）、STM32G4/H5/H7 CORDIC、Cortex-M VSQRT | 后端可选：`GENERIC / LUT / TMU / CORDIC / CMSIS` |
| 饱和运算、SIMD | Cortex-M4/M7（`__SSAT`、DSP 扩展）、M55（Helium） | 定点内核里通过 `dpc_port` 的内联函数调用 |
| CLA 限制（不支持递归、函数指针、`double`，整型支持受限） | C2000 CLA | 标记 `DPC_CLA_SAFE` 的子集：PI、2P2Z/3P3Z、一阶滤波、Clarke/Park、SVPWM；CI 里单独用 CLA 编译器编译 |
| 结构体对齐、CPU 与 CLA 共享内存 | C2000 | 共享结构体只用 32 位成员，静态断言大小 |
| 编译器扩展语法 | TI / GCC / Clang / IAR / Keil（armclang） / GHS / Tasking | 全部集中在 `dpc_compiler.h` |
| C 标准支持 | 老旧工具链 | 基线 **C99**（不使用 VLA），可选用 C11 的 `_Static_assert` |

### 3.7 编码规范

- 完整规范见 `DPCK_Coding_Standard.md`。以 **MISRA C:2012** 为目标，维护一份偏离清单。
- 工具：clang-format（统一风格）、cppcheck + MISRA 插件、clang-tidy；GCC/Clang 用 `-Wall -Wextra -Wconversion -Wdouble-promotion -Wshadow -Werror` 编译。
- 如果以后要用在功能安全产品里（IEC 61508 / ISO 26262 / IEC 60730 Class B），现在就留好需求追溯接口：每个算法的设计文档对应测试用例编号。

---

## 4. L0 移植层（L0/core + port/）

| 文件 / 模块 | 内容 | 优先级 |
|------------|------|-------|
| `dpc_types.h` | `dpc_f32_t/f64/q15/q31`、`dpc_status_t`、定宽整型 | P0 |
| `dpc_compiler.h` | `DPC_INLINE`、`DPC_STATIC_INLINE`、`DPC_FORCE_INLINE`、`DPC_RAMFUNC`、`DPC_ALIGN(n)`、`DPC_RESTRICT`、`DPC_LIKELY/UNLIKELY`、`DPC_UNUSED` | P0 |
| `dpc_assert.h` | `DPC_ASSERT`（可配置成空、死循环或用户回调）、`DPC_STATIC_ASSERT` | P0 |
| `dpc_config.h` | 配置入口（固定文件）：包含 Kconfig 生成的 `dpc_autoconf.h` 和编译期一致性检查 `dpc_config_check.h`，详见 `DPCK_Kconfig.md` | P0 |
| `dpc_barrier.h` | `DPC_MEM_BARRIER()`、`DPC_COMPILER_BARRIER()`，各平台实现在 `port/` | P0 |
| `dpc_finite.h` | 统一 GCC/Clang、MSVC 和 TI CPU 的浮点有限值判断，供初始化与参数校验使用 | P0 |
| `dpc_math_backend.h` | 正弦与开方后端的统一接口，由 Kconfig 从 `port/` 选择实现 | P0 |
| `dpc_version.h` | 语义化版本号宏 | P0 |
| `port/generic` | 纯 C 参考实现，所有平台都能用，同时作为测试基准 | P0 |
| `port/host` | 主机平台：libm 后端、浮点异常陷阱（测试用） | P0 |
| `port/armv7a` | Cortex-A9（Zynq-7000）：VFPv3 硬件开方、`dmb` 内存屏障、PMU 周期计数器读取（基准用） | P0 |
| `port/c28x` | C28x（F2837x）：TMU 内在函数（`__sin`、`__cos`、`__atan2`、`__sqrt`、`__divf32` 等）、FPU32、段放置 | P0 |
| `port/c28x/cla` | CLA 兼容适配：CLA 安全子集的说明和限制检查 | P0 |
| `port/armv7m` | Cortex-M：CMSIS 内联函数、可选 CMSIS-DSP 后端、可选 STM32 CORDIC | P1 |
| `port/riscv` | 通用 RV32F；可选 P 扩展（SIMD） | P2 |
| `port/aarch64`、`port/armv7r` | Zynq UltraScale+ 的 A53 / R5F | P2 |

**后端选择**全部通过 Kconfig 完成（例如 F2837x 上默认选 TMU 后端，Zynq 上默认选通用多项式 + VFP 硬件开方），生成的 `dpc_autoconf.h` 里每个选项都是 0/1 宏。详见 `DPCK_Kconfig.md`。

---

## 5. L1 基础算法层（L1/math + L1/dsp）

### 5.1 math —— 快速数学与基本运算

| 模块 | 内容 | 优先级 |
|------|------|-------|
| `dpc_const` | π、2π、1/√3、√3/2、2/3 等常量（f32/q31） | P0 |
| `dpc_basic` | 限幅 / 饱和、符号、绝对值、最小 / 最大、死区、斜坡取值、`isfinite` | P0 |
| `dpc_angle` | 角度取模（[0,2π)、[-π,π)）、角度差（带回绕）、电角度和机械角度互换 | P0 |
| `dpc_trig` | sin、cos、sincos 联合计算（查表 + 线性插值 / 多项式 / 硬件后端）、atan2（多项式近似，误差 < 1e-4 rad 级别） | P0 |
| `dpc_fastmath` | 快速倒数、快速开方 / 平方根倒数、模长（hypot）、exp/log（NTC 用，可用多项式近似） | P0 |
| `dpc_fixed` | Q15/Q31 加减乘（饱和）、移位缩放、浮点和定点互转、Q 格式乘除 | P1 |
| `dpc_poly` | Horner 多项式求值 | P1 |
| `dpc_interp` | 一维查表线性插值（等间距 O(1) / 非等间距二分）、二维双线性插值（MTPA、效率图、损耗表） | P0（1D）/ P1（2D） |
| `dpc_matrix` | **固定尺寸**小矩阵：2×2、3×3、4×4 的加乘、转置、求逆（给 EKF 和观测器用）；不做通用 BLAS | P1 |
| `dpc_stat` | 均值、方差（Welford 在线算法）、最大 / 最小跟踪 | P2 |

### 5.2 dsp —— 滤波与变换

| 模块 | 内容 | 优先级 |
|------|------|-------|
| `dpc_lpf1` / `dpc_hpf1` | 一阶低通 / 高通（前向欧拉、后向欧拉、双线性三种离散化，在 init 里选择） | P0 |
| `dpc_biquad` | 二阶节：DF1、DF2T；级联 biquad；设计函数（低通、高通、带通、陷波、全通），由截止频率和 Q 值计算系数 | P0 |
| `dpc_notch` | 陷波器（例如 PFC 电压环滤除 2 倍工频纹波，电机机械谐振抑制），支持在线改中心频率 | P0 |
| `dpc_mavg` | 滑动平均（递推求和，定期全量重算以消除浮点漂移） | P0 |
| `dpc_median` | 3 点 / 5 点中值滤波（去除 ADC 毛刺） | P1 |
| `dpc_fir` | 小阶数 FIR（可选用 CMSIS 后端） | P2 |
| `dpc_goertzel` | 单频点 DFT（谐波检测、FRA 用） | P1 |
| `dpc_sdft` | 滑动 DFT（多谐波在线检测） | P2 |
| `dpc_transform` | Clarke（三相 / 两相电流输入两种）、反 Clarke、Park、反 Park、abc→dq0 合成、αβ 旋转 | P0 |
| `dpc_symcomp` | 对称分量分解（正序 / 负序 / 零序，给不平衡电网用） | P1 |
| `dpc_integrator` | 离散积分器（欧拉 / 梯形），带限幅、带角度回绕 | P0 |
| `dpc_diff` | 带滤波的微分器 | P1 |
| `dpc_kalman1` | 一维 / 二维线性卡尔曼滤波，α-β 跟踪滤波 | P2 |

---

## 6. L2 控制与电力电子组件层（L2/ctrl + L2/pe）

这一层是整个库的核心价值所在：它把"数学"变成"电力电子工程师能直接拿来搭系统的积木"。

### 6.1 ctrl/controller —— 控制器

| 模块 | 内容 | 优先级 |
|------|------|-------|
| `dpc_pi` | 并联型 / 串联型 PI；抗饱和（钳位法、反算法）；积分冻结；预置值 / 无扰切换；输出限幅可以在线改（电压极限圆要用） | P0 |
| `dpc_pid` | 带微分滤波的 PID；微分作用于反馈或误差可选；设定值加权（2 自由度） | P0 |
| `dpc_2p2z` / `dpc_3p3z` | 数字电源常用的 Type II / Type III 补偿器；两段式计算（见 3.2）；输出限幅；系数由 `dpck_tools` 根据穿越频率和相位裕度设计 | P0 |
| `dpc_pr` | 比例谐振 / 准 PR（并网电流控制、单相逆变器）；支持多谐波并联（3、5、7、11、13 次）；支持频率自适应（跟随 PLL） | P0 |
| `dpc_repetitive` | 重复控制（带 Q 滤波器和相位超前补偿），用于周期性扰动抑制 | P2 |
| `dpc_deadbeat` | 无差拍电流控制（含一拍延时补偿） | P2 |
| `dpc_adrc` | 一阶 / 二阶线性 ADRC（LESO + 状态误差反馈），用于速度环和电压环 | P1 |
| `dpc_smc` | 滑模控制（带边界层 / 饱和函数抑制抖振） | P2 |
| `dpc_gainsched` | 增益调度（根据工作点插值调整控制器参数，例如 LLC 不同频段、PFC 轻重载） | P1 |
| `dpc_ff` | 前馈组件：输入电压前馈、解耦前馈 | P1 |

### 6.2 ctrl/ref —— 参考与信号生成

| 模块 | 内容 | 优先级 |
|------|------|-------|
| `dpc_ramp` | 斜率限幅器（上下坡率可不同） | P0 |
| `dpc_scurve` | S 曲线 / 加加速度受限轨迹 | P1 |
| `dpc_softstart` | 软启动参考生成（线性 / 指数 / 自定义曲线） | P0 |
| `dpc_sinegen` | 正交正弦振荡器（递推旋转，无需每拍算三角函数；带幅值修正防发散） | P0 |
| `dpc_prbs` / `dpc_chirp` | 伪随机序列、扫频信号（系统辨识用） | P2 |

### 6.3 pe/sync —— 锁相与同步

| 模块 | 内容 | 优先级 |
|------|------|-------|
| `dpc_srfpll` | 同步参考坐标系 PLL（三相平衡电网） | P0 |
| `dpc_sogi` | 二阶广义积分器（三阶积分离散化，减小数值误差） | P0 |
| `dpc_spll_sogi` | 单相 SOGI-PLL | P0 |
| `dpc_dsogi_pll` | 双 SOGI-PLL（三相不平衡 / 畸变电网） | P1 |
| `dpc_ddsrf_pll` | 解耦双同步坐标系 PLL | P2 |
| `dpc_sogi_fll` | SOGI-FLL（频率锁定环，频率跳变场合） | P2 |
| `dpc_ato` | 角度跟踪观测器（对 sin/cos 信号做锁相，同时给旋变解码、反电动势锁相、霍尔插值用） | P0 |
| `dpc_zcd` | 过零检测（带滞环和去抖，图腾柱 PFC 用） | P0 |
| `dpc_freqmeas` | 频率测量 | P1 |

### 6.4 pe/modulation —— 调制

| 模块 | 内容 | 优先级 |
|------|------|-------|
| `dpc_spwm` | 单相 / 三相正弦调制，单极性 / 双极性 | P0 |
| `dpc_svpwm` | 三相两电平 SVPWM：**min-max 零序注入实现**（与七段式等效，计算量小），以及传统扇区法（需要扇区号和矢量作用时间的场合）；五段式 | P0 |
| `dpc_dpwm` | 不连续 PWM（DPWM0/1/2/3、DPWMMIN/MAX），降低开关损耗 | P1 |
| `dpc_thi` | 三次谐波注入 | P1 |
| `dpc_overmod` | 过调制（单模 / 双模，直到六步运行） | P1 |
| `dpc_svpwm3l` | 三电平 SVPWM（NPC / T 型 / Vienna）+ 中点电位平衡 | P2 |
| `dpc_phaseshift` | 移相调制：全桥移相（PSFB），DAB 的 SPS / EPS / DPS / TPS | P1 |
| `dpc_pfm` | 频率调制辅助（LLC：频率 / 周期转换，限频，频率抖动） | P1 |
| `dpc_burst` | 突发模式（轻载间歇工作，带滞环） | P1 |
| `dpc_interleave` | 多相交错相位管理（相数变化时重新分配相位，切相） | P1 |
| `dpc_deadtime_comp` | 死区补偿（基于电流极性，带过零区平滑），三相逆变器和电机共用 | P0 |
| `dpc_minpulse` | 最小脉宽处理 / 窄脉冲消除 | P1 |
| `dpc_dither` | 开关频率抖动（展频降低 EMI） | P2 |

### 6.5 pe/measure —— 测量与分析

| 模块 | 内容 | 优先级 |
|------|------|-------|
| `dpc_adc_cal` | ADC 增益 / 偏置校正、上电零偏自动标定 | P0 |
| `dpc_rms` | 周期同步 RMS（配合过零或 PLL 确定周期），滑窗 RMS | P0 |
| `dpc_power` | 有功、无功、视在功率，功率因数（单相 / 三相） | P0 |
| `dpc_thd` | 基于 Goertzel / sDFT 的 THD 和单次谐波分析 | P2 |
| `dpc_energy` | 电能累计（高精度累加） | P1 |
| `dpc_ntc` | NTC 温度换算（Steinhart-Hart / B 值公式 / 查表） | P0 |

### 6.6 pe/protect —— 保护原语

| 模块 | 内容 | 优先级 |
|------|------|-------|
| `dpc_thresh` | 阈值比较 + 滞环 + 去抖计数（过压、欠压、过流、过温通用） | P0 |
| `dpc_i2t` | I²t 热累积 / 反时限保护 | P1 |
| `dpc_derate` | 降额曲线（温度、输入电压等，按插值表限制功率 / 电流） | P1 |
| `dpc_fault` | 故障字管理：锁存、优先级、可恢复 / 不可恢复、自动重试次数和间隔 | P0 |
| `dpc_plausibility` | 合理性检查：变化率、冗余信号一致性、传感器断线 | P2 |

> 注意：**硬件级快速过流保护必须由比较器 / 刹车（Trip Zone、Break）完成**，软件保护只能作为第二道防线。文档里要写清楚这一点。

### 6.7 ctrl/observer —— 通用观测器框架

| 模块 | 内容 | 优先级 |
|------|------|-------|
| `dpc_luenberger` | 2 阶 / 3 阶龙伯格观测器 | P2 |
| `dpc_ekf` | 小规模扩展卡尔曼滤波框架（状态维度 ≤ 4，用固定尺寸矩阵） | P2 |
| `dpc_dob` | 扰动观测器（负载扰动、参数失配补偿） | P1 |

电机专用观测器（SMO、磁链观测器、高频注入等）放在 L3 motor，但会用到这里的积木。

### 6.8 ctrl/ident —— 频率响应与辨识（强烈建议，常被忽视）

| 模块 | 内容 | 优先级 |
|------|------|-------|
| `dpc_fra` | **软件频率响应分析仪**：在环路中注入扫频小信号，用单频 DFT 测出环路增益和相位，得到波特图（类似 TI SFRA）。数字电源调试和量产验证的利器 | P1 |
| `dpc_relay_tune` | 继电器反馈自整定（得到临界增益和周期，给出 PI 初值） | P2 |

---

## 7. L3 应用层 —— 公共运行框架（app/common）

| 模块 | 内容 | 优先级 |
|------|------|-------|
| `dpc_fsm` | 轻量状态机框架（表驱动；进入 / 退出 / 运行动作；不用函数指针的版本用于 CLA 和 MISRA 严格场合） | P0 |
| `dpc_seq` | 通用电源时序：初始化 → 自检 → 预充电 → 软启动 → 运行 → 停机 → 故障 → 恢复 | P0 |
| `dpc_param_shadow` | 跨上下文参数原子更新（见 3.3） | P0 |
| `dpc_ratediv` | 多速率分频辅助（在快速中断里生成慢速节拍） | P1 |
| `dpc_scope` | 轻量数据记录器（环形缓冲，触发捕获），调试用，可通过串口 / 调试器导出 | P1 |

**应用层与 BSP 的接口约定**

```
   ADC 原始值 ──► [用户 BSP: 换算成物理量] ──► dpc_xxx_in_t
                                                  │
                                         dpc_xxx_fast_step()
                                                  │
   PWM 寄存器 ◄── [用户 BSP: 归一化 → 计数值] ◄── dpc_xxx_out_t
```

- `in_t`：物理量（V、A、rad）+ 有效标志。
- `out_t`：归一化占空比（0~1）、移相（-1~1 或弧度）、开关周期（s）、PWM 使能请求、ADC 触发点建议值（用于单电阻采样等需要移动采样点的场合）。
- 应用层**不直接关 PWM**，而是输出 `pwm_enable` 请求和故障字，由 BSP 执行（同时硬件保护独立动作）。

---

## 8. L3 应用层 —— 电源拓扑应用（app/power）

每个拓扑应用都包含：控制核心（快速 / 慢速环）、运行时序（软启动、模式切换）、保护配置、配套的 `sim/` 对象模型和仿真用例。

### 8.1 dcdc —— DC-DC 变换器

| 应用 | 关键算法内容 | 优先级 |
|------|-------------|-------|
| Buck / Boost / Buck-Boost | 电压模式（2P2Z/3P3Z）；平均电流模式（双环）；峰值电流模式（输出 DAC 参考 + 斜坡补偿参数）；同步整流控制（轻载二极管仿真）；输入电压前馈 | P0 |
| 多相交错 Buck / Boost | 均流环、相数切换（切相 / 加相）、相位重排 | P1 |
| 四开关 Buck-Boost | Buck / Boost / Buck-Boost 三种模式平滑切换 | P1 |
| 双向 Buck/Boost | 充放电模式切换、电流方向过零处理 | P1 |
| 移相全桥（PSFB） | 移相控制、ZVS 优化（自适应死区）、同步整流时序、峰值电流模式、轻载突发 | P1 |
| LLC 谐振变换器 | 变频控制（周期输出）、混合控制（低频段加移相 / 占空比）、增益调度、软启动（从高频开始扫）、突发模式、同步整流时序控制、容性区保护 | P1 |
| CLLC（双向谐振） | 正 / 反向模式、同步整流、模式切换 | P2 |
| 双有源桥（DAB） | SPS / EPS / DPS / TPS 调制；功率前馈；电流应力最小 / 回流功率最小的优化（离线计算后查表）；ZVS 范围扩展 | P1 |
| 反激（数字控制） | QR / 谷底切换、频率折返、输出电压 / 恒流控制 | P2 |

### 8.2 acdc —— AC-DC / PFC

| 应用 | 关键算法内容 | 优先级 |
|------|-------------|-------|
| 单相 Boost PFC | 平均电流模式；电压外环（陷波滤除 2 倍工频）；输入电压前馈（1/Vrms²）；CCM/DCM 判断和占空比前馈补偿；轻载切相 / 跳周期 | P0 |
| 交错 PFC | 两相 / 三相交错、相电流均衡、轻载切相 | P1 |
| 图腾柱无桥 PFC | 过零区处理（低频管死区、过零软启动占空比，抑制电流尖峰）、极性判断（带滞环）、低频桥臂控制、突发模式 | P1 |
| 三相 Vienna 整流 | 三电平调制 + 中点电位平衡、dq 电流控制、PLL | P2 |
| 三相两电平 PWM 整流（AFE） | dq 解耦电流控制、直流电压外环、不平衡电网处理（正负序控制） | P2 |

### 8.3 dcac —— 逆变

| 应用 | 关键算法内容 | 优先级 |
|------|-------------|-------|
| 单相离网逆变器 | 电压电流双环（PR + 谐波补偿 或 重复控制）、非线性负载、直流偏置抑制 | P1 |
| 单相并网逆变器 | SOGI-PLL、PR 电流控制、电网电压前馈、孤岛检测（主动频率偏移、Sandia 频率 / 电压偏移） | P1 |
| 三相并网逆变器 | SRF / DSOGI-PLL、dq 电流控制 + 解耦、LCL 有源阻尼（电容电流反馈）、谐波补偿、低 / 高电压穿越（LVRT/HVRT）、无功调度 | P1 |
| 构网型逆变器 | 下垂控制、虚拟同步机（VSG）、虚拟阻抗、预同步 | P2 |
| UPS / 储能 PCS | 离并网无缝切换、充放电模式 | P2 |

### 8.4 energy —— 新能源与电池

| 应用 | 关键算法内容 | 优先级 |
|------|-------------|-------|
| MPPT | 扰动观察法（P&O，定步长 / 变步长）、电导增量法、全局 MPPT（局部遮挡时扫描）、限功率运行 | P1 |
| 电池充电 | CC / CV / 涓流 / 浮充多段充电、温度补偿、充电终止判断 | P1 |
| 电量估计（可选） | 安时积分 + 开路电压校正；EKF（等效电路模型） | P2 |

---

## 9. L3 应用层 —— 电机应用（app/motor）

### 9.1 foc —— 磁场定向控制核心

| 模块 | 关键算法内容 | 优先级 |
|------|-------------|-------|
| `dpc_foc_core` | 电流环：Clarke → Park → dq PI → 解耦前馈（`vd_ff = -ωe·Lq·iq`，`vq_ff = ωe·(Ld·id + ψf)`）→ 电压极限圆限幅（d 轴优先 / q 轴优先 / 比例缩放）→ 反 Park → SVPWM → 死区补偿。**角度作为输入**，与角度来源解耦 | P0 |
| `dpc_foc_speed` | 速度环（PI / ADRC）、加减速斜坡、转矩限幅 | P0 |
| `dpc_foc_pos` | 位置环、前馈（速度 / 加速度） | P1 |
| `dpc_mtpa` | 最大转矩电流比：解析式（IPM）/ 查表 | P1 |
| `dpc_fw` | 弱磁：电压反馈闭环弱磁 / 查表前馈；MTPV | P1 |
| `dpc_vdc_comp` | 母线电压纹波补偿（调制比按实测 Vdc 归一化） | P0 |
| `dpc_torque_mode` | 转矩控制模式（由转矩指令换算 iq/id） | P1 |

### 9.2 sensor —— 位置 / 速度传感器处理

| 模块 | 关键算法内容 | 优先级 |
|------|-------------|-------|
| `dpc_enc_inc` | 增量编码器：M 法 / T 法 / M/T 法测速，Z 脉冲校正，零位对齐 | P0 |
| `dpc_hall` | 霍尔：扇区解码、扇区内角度插值（基于速度外推或 PLL）、霍尔安装偏差校正 | P0 |
| `dpc_resolver` | 软件旋变解码（对激励解调后的 sin/cos 用 ATO 锁相） | P1 |
| `dpc_sincos_enc` | Sin/Cos 编码器细分 | P2 |
| `dpc_abs_enc` | 绝对值编码器处理（多圈计数、跳变检测）；通信协议不在库内 | P2 |

### 9.3 sensorless —— 无感控制

| 模块 | 关键算法内容 | 优先级 |
|------|-------------|-------|
| `dpc_smo` | 滑模观测器（sigmoid / 饱和函数）+ PLL 提取角度和速度，含滤波相位补偿 | P0 |
| `dpc_flux_obs` | 非线性磁链观测器（Ortega 型，SPM 效果好，开源社区验证充分） | P1 |
| `dpc_eemf_obs` | 扩展反电动势观测器（IPM 电机） | P1 |
| `dpc_hfi` | 高频注入（脉振 / 旋转），零速和低速位置估计 | P2 |
| `dpc_ipd` | 初始位置检测（电感饱和脉冲法）、NS 极性判断 | P1 |
| `dpc_startup` | 启动策略：预定位、I/f 启动、V/f 启动、开环到闭环平滑切换（角度误差逐步收敛） | P0 |
| `dpc_flying_start` | 顺风 / 逆风启动（转速追踪） | P2 |

### 9.4 sixstep —— BLDC 方波控制

| 模块 | 关键算法内容 | 优先级 |
|------|-------------|-------|
| `dpc_sixstep` | 换相表、PWM 方式（H_PWM-L_ON 等）、霍尔换相 | P1 |
| `dpc_bemf_zc` | 反电动势过零检测（虚拟中性点）、30° 延时换相、续流屏蔽 | P1 |

### 9.5 acim —— 异步电机

| 模块 | 关键算法内容 | 优先级 |
|------|-------------|-------|
| `dpc_vf` | V/f 控制（带转矩提升、转差补偿） | P1 |
| `dpc_ifoc` | 间接磁场定向（转差频率计算） | P2 |
| `dpc_rotor_flux_obs` | 转子磁链观测（电流模型 / 电压模型 / 混合模型） | P2 |
| `dpc_mras` | MRAS 无感速度估计 | P2 |

### 9.6 current_sense —— 电流采样相关

| 模块 | 关键算法内容 | 优先级 |
|------|-------------|-------|
| `dpc_shunt3` | 三电阻 / 双电阻：按扇区选择可靠的两相，算第三相 | P0 |
| `dpc_shunt1` | 单电阻电流重构：PWM 移相 / 采样窗口计算，输出 ADC 触发点建议值 | P1 |
| `dpc_offset_cal` | 上电电流零偏标定 | P0 |

### 9.7 ident —— 参数辨识与自整定

| 模块 | 关键算法内容 | 优先级 |
|------|-------------|-------|
| `dpc_id_rs` | 定子电阻（直流注入，扣除逆变器压降） | P1 |
| `dpc_id_ldlq` | d/q 轴电感（高频注入 / 脉冲法） | P1 |
| `dpc_id_flux` | 永磁磁链（开环旋转测反电动势） | P1 |
| `dpc_id_mech` | 转动惯量和摩擦（加速度测试） | P2 |
| `dpc_id_enc_align` | 编码器零位自动对齐 | P0 |
| `dpc_autotune` | 根据辨识参数自动计算电流环 / 速度环 PI 增益（零极点对消 + 带宽设定） | P1 |
| `dpc_id_inverter` | 逆变器非线性（死区效应）特性测量 | P2 |

### 9.8 motion 与补偿

| 模块 | 关键算法内容 | 优先级 |
|------|-------------|-------|
| `dpc_traj` | 梯形 / S 曲线轨迹规划 | P2 |
| `dpc_cogging_comp` | 齿槽转矩补偿（查表，角度索引） | P2 |
| `dpc_resonance` | 机械谐振抑制（陷波，可自适应定位谐振频率） | P2 |
| `dpc_friction_comp` | 摩擦补偿（库仑 + 粘滞） | P2 |

### 9.9 motor 框架

| 模块 | 内容 | 优先级 |
|------|------|-------|
| `dpc_motor_app` | 电机应用组合器：把角度来源（编码器 / 霍尔 / 观测器）+ FOC 核心 + 启动策略 + 保护组合起来；状态机：空闲 → 零偏标定 → 定位 / 初始位置检测 → 启动 → 运行 → 停机 → 故障 | P0 |
| `dpc_motor_protect` | 堵转检测、缺相检测、超速、过温降额、制动电阻控制（泵升电压） | P0 |
| `dpc_motor_param` | 电机参数结构体（Rs、Ld、Lq、ψf、极对数、J、B）及标幺化 | P0 |

> **组合优于回调**：FOC 核心不通过函数指针调用观测器，而是由 `dpc_motor_app` 先调用选定的角度来源，再把角度传给 FOC 核心。这样 CLA 可用，MISRA 友好，每个部分也能单独测试。

---

## 10. 目录结构

### 10.1 总体布局

```
dpck/
├── Kconfig                         # Kconfig 根，只 source 各子目录（见 DPCK_Kconfig.md）
├── CMakeLists.txt                  # 顶层构建入口
├── README.md  LICENSE  NOTICE  CHANGELOG.md
├── .clang-format  .clang-tidy  .editorconfig  .gitattributes  .gitignore
│
├── configs/                        # 预置配置 defconfig（每个平台 / 每个 CPU 核一份）
│
├── include/                       # 【公共头文件】以本目录为包含根
│   ├── dpck.h                      # 总头文件（按配置包含所有已启用模块）
│   ├── L0/
│   │   └── core/                   # 类型、编译器抽象、断言、状态码、配置入口、版本
│   ├── L1/
│   │   ├── math/                   # 快速数学、定点、插值、小矩阵
│   │   └── dsp/                    # 滤波器、坐标变换、积分器
│   ├── L2/
│   │   ├── ctrl/                   # 控制
│   │   │   ├── controller/         # PI、PID、2P2Z/3P3Z、PR、ADRC ……
│   │   │   ├── ref/                # 斜坡、软启动、正弦发生器 ……
│   │   │   ├── observer/           # 龙伯格、EKF、扰动观测器
│   │   │   └── ident/              # FRA、继电器自整定
│   │   └── pe/                     # 电力电子组件
│   │       ├── sync/               # PLL、SOGI、ATO、过零检测
│   │       ├── modulation/         # SPWM、SVPWM、DPWM、移相、死区补偿 ……
│   │       ├── measure/            # ADC 校正、RMS、功率、NTC ……
│   │       └── protect/            # 阈值、I²t、降额、故障管理
│   └── L3/
│       └── app/                    # 应用
│           ├── common/             # 状态机、时序、参数影子、数据记录器
│           ├── power/
│           │   └── dcdc/  acdc/  dcac/  energy/
│           └── motor/
│               ├── foc/  sensor/  sensorless/  sixstep/  acim/
│               └── isense/  ident/  motion/  framework/
│
├── src/                            # 【源文件】分层目录与 include/ 镜像
│   ├── L0/core/
│   ├── L1/                        # math/、dsp/
│   ├── L2/                        # ctrl/、pe/
│   └── L3/app/                    # common/、power/、motor/
│
├── port/                           # 【L0 平台移植】按 CPU 架构划分，不按芯片划分
│   ├── Kconfig                     # 平台选择、硬件能力、数学后端、代码段
│   ├── generic/                    # 纯 C 参考实现：所有平台的兜底，也是测试基准
│   ├── host/                       # 主机
│   ├── armv7a/                     # Cortex-A9（Zynq-7000）：VFPv3、内存屏障、PMU 计数器
│   ├── c28x/                       # C28x（F2837x）：FPU32、TMU、内在函数、段放置
│   │   └── cla/                    #     CLA 专用：限制说明、CLA 安全子集的适配
│   └── （后续）armv7m/  riscv/  aarch64/  armv7r/
│
├── cmake/
│   ├── dpck.cmake                  # 读取 .config，按约定生成源文件清单和编译选项
│   ├── kconfig.cmake               # menuconfig / guiconfig / savedefconfig 目标
│   └── toolchains/
│       ├── host-gcc.cmake  host-clang.cmake  host-msvc.cmake
│       ├── arm-cortex-a9-none-eabi.cmake          # Zynq 裸机 / FreeRTOS
│       ├── arm-cortex-a9-linux-gnueabihf.cmake    # Zynq Linux 用户态
│       ├── ti-c2000-cgt.cmake                     # F2837x C28x
│       └── ti-c2000-cla.cmake                     # F2837x CLA
│
├── tools/                          # 【所有脚本和离线工具】不进目标代码
│   ├── requirements.txt            # Python 依赖（版本锁定）
│   ├── Kconfig.host                # 主机专用选项（测试、仿真、绑定）
│   ├── kconfig/                    # Kconfig 封装、头文件 / 源文件清单生成、规则检查
│   ├── codegen/                    # f64 生成器、查表生成器
│   ├── export/                     # 导出 CCS / Vitis 工程用的源码包
│   ├── ci/                         # 分层检查、头文件自包含检查、编码检查、注释检查
│   └── dpck_tools/                 # Python 包
│       ├── design/                 #     补偿器、滤波器、PR、PLL 设计与离散化
│       ├── ref/                    #     算法的 Python 参考实现（目录结构镜像 src/）
│       ├── golden/                 #     黄金向量生成
│       └── plot/                   #     波形、波特图
│
├── test/
│   ├── unit/                       # 单元测试（目录结构镜像 src/）
│   ├── golden/                     # 黄金向量数据（目录结构镜像 src/）
│   ├── sil/                        # 闭环仿真用例
│   │   ├── power/  motor/
│   └── pil/                        # 板上测试固件
│       ├── zynq7000/  f2837xs/
│
├── sim/                            # 【仅主机】被控对象模型和仿真框架
│   ├── plant/
│   │   ├── power/                  #     buck、boost、llc、dab、pfc、lcl、grid ……
│   │   └── motor/                  #     pmsm、acim、逆变器（含死区和压降）
│   └── runner/                     #     定步长闭环仿真框架，输出 CSV
│
├── bindings/
│   ├── python/  plecs/  simulink/
│
├── benchmark/
│   ├── cases/                      # 基准用例（目录结构镜像 src/）
│   └── platform/
│       ├── zynq7000/               #     PMU 周期计数器
│       └── f2837xs/                #     CPU Timer 计时
│
├── examples/
│   ├── host/                       # 主机闭环仿真示例
│   ├── zynq7000/
│   │   ├── bsp_adapter/            #     参考适配：AXI 寄存器 ↔ 归一化输入输出
│   │   ├── foc_encoder/
│   │   └── buck/
│   └── f2837xs/
│       ├── bsp_adapter/            #     参考适配：ADC/ePWM ↔ 归一化输入输出
│       ├── foc_encoder/
│       ├── buck/
│       └── pfc_boost/
│
├── third_party/
│   └── unity/                      # Unity 测试框架（固定版本，保留原许可证）
│
└── docs/
    ├── DPCK_*.md                   # 架构规划、决策记录、编码规范、Kconfig 规划
    ├── algorithms/                 # 算法文档（目录结构镜像 src/）
    ├── guides/                     # 应用指南（按拓扑 / 电机类型）
    ├── porting/                    # zynq7000.md、f2837xs.md、新平台移植指南
    └── api/                        # Doxygen 输出（不提交）
```

### 10.2 目录与分层的对应

| 层 | 目录 |
|----|------|
| L0 移植层 | `include/L0/core/`、`src/L0/core/`、`port/` |
| L1 基础算法层 | `include/L1/{math,dsp}/`、`src/L1/{math,dsp}/` |
| L2 组件层 | `include/L2/{ctrl,pe}/`、`src/L2/{ctrl,pe}/` |
| L3 应用层 | `include/L3/app/`、`src/L3/app/` |
| 支撑（不进目标代码） | `tools/`、`test/`、`sim/`、`bindings/`、`benchmark/`、`examples/`、`docs/` |

### 10.3 镜像原则

**同一个模块在每棵目录树里的相对路径都一样**。知道一个模块在 `src/` 下的位置，就能找到它的全部相关文件。以 PI 控制器为例：

| 内容 | 路径 |
|------|------|
| 聚合头文件 | `include/L2/ctrl/controller/dpc_pi.h` |
| 各精度头文件 | `include/L2/ctrl/controller/dpc_pi_f32.h`、`dpc_pi_f64.h`（生成） |
| 源文件 | `src/L2/ctrl/controller/dpc_pi_f32.c`、`dpc_pi_f64.c`（生成） |
| Kconfig 选项 | `src/L2/ctrl/controller/Kconfig` 中的 `MOD_PI` |
| Python 参考实现 | `tools/dpck_tools/ref/L2/ctrl/controller/pi.py` |
| 黄金向量 | `test/golden/L2/ctrl/controller/dpc_pi_cases.h` |
| 单元测试 | `test/unit/L2/ctrl/controller/test_dpc_pi.c` |
| 基准 | `benchmark/cases/L2/ctrl/controller/bench_dpc_pi.c` |
| 算法文档 | `docs/algorithms/L2/ctrl/controller/pi.md` |

### 10.4 构建产物（不提交版本库）

```
build/<配置名>/
├── .config
├── generated/
│   ├── L0/core/dpc_autoconf.h
│   ├── dpc_sources.cmake  dpc_sources.txt  dpc_sources_cla.txt
└── lib/  libdpck.a 或 dpck.lib
```

> 以 `include/` 为包含根。应用可使用 `#include "L2/ctrl/controller/dpc_pi.h"` 或直接包含总头文件 `dpck.h`。

---

## 11. 关键接口示例

### 11.1 编译器抽象（节选）

```c
/* L0/core/dpc_compiler.h —— 只处理"语法差异"，平台选择由 Kconfig 决定 */
#include "L0/core/dpc_config.h"

#if defined(__TI_COMPILER_VERSION__)            /* TI cl2000（C28x / CLA） */
    #define DPC_STATIC_INLINE       static inline
    #define DPC_FORCE_INLINE        static inline __attribute__((always_inline))
    #define DPC_SECTION(name)       __attribute__((section(name)))
#elif defined(__GNUC__) || defined(__clang__)   /* GCC / Clang（Zynq、主机） */
    #define DPC_STATIC_INLINE       static inline
    #define DPC_FORCE_INLINE        static inline __attribute__((always_inline))
    #define DPC_SECTION(name)       __attribute__((section(name)))
    #define DPC_LIKELY(x)           __builtin_expect(!!(x), 1)
    #define DPC_UNLIKELY(x)         __builtin_expect(!!(x), 0)
#elif defined(_MSC_VER)                         /* MSVC（主机，PLECS/Simulink 绑定） */
    #define DPC_STATIC_INLINE       static __inline
    #define DPC_FORCE_INLINE        static __forceinline
    #define DPC_SECTION(name)       /* 主机上不需要段放置 */
#else
    #error "DPCK: 不支持的编译器，请在 dpc_compiler.h 中添加适配"
#endif

/* 段名来自 Kconfig：F2837x 默认 ".TI.ramfunc"，Zynq 默认 ".dpc_fast_text" */
#if DPC_CFG_SECT_RAMFUNC_ENABLE
    #define DPC_RAMFUNC             DPC_SECTION(DPC_CFG_SECT_RAMFUNC_NAME)
#else
    #define DPC_RAMFUNC
#endif

#ifndef DPC_LIKELY
    #define DPC_LIKELY(x)           (x)
    #define DPC_UNLIKELY(x)         (x)
#endif
```

> 各编译器的属性语法以对应手册为准。要点是：**语法差异集中在这一个文件；平台和段名由 Kconfig 决定；`dpc_config_check.h` 负责核对 Kconfig 选的平台和实际编译器是否一致。**

### 11.2 PI 运行函数（热点路径，内联）

```c
DPC_STATIC_INLINE dpc_f32_t dpc_pi_run_f32(dpc_pi_f32_t *pi, dpc_f32_t err)
{
    dpc_f32_t p  = pi->kp * err;
    dpc_f32_t i  = pi->integ + pi->ki_ts * err;
    dpc_f32_t u  = p + i;

    if (u > pi->out_max) {              /* 钳位法抗饱和 */
        u = pi->out_max;
        if (err < 0.0f) { pi->integ = i; }   /* 只允许向退出饱和的方向积分 */
        pi->is_saturated = 1u;
    } else if (u < pi->out_min) {
        u = pi->out_min;
        if (err > 0.0f) { pi->integ = i; }
        pi->is_saturated = 1u;
    } else {
        pi->integ = i;
        pi->is_saturated = 0u;
    }
    pi->out = u;
    return u;
}
```

### 11.3 电机 FOC 应用接口

```c
typedef struct {
    dpc_abc_f32_t i_abc;           /* 三相电流 [A] */
    dpc_f32_t     vdc;             /* 母线电压 [V] */
    dpc_f32_t     theta_e_sensor;  /* 传感器电角度 [rad]，范围 [0, 2π)，sensor_valid 为 1 时有效 */
    uint16_t      sensor_valid;
} dpc_mc_in_f32_t;

typedef struct {
    dpc_f32_t duty[3];         /* 归一化占空比 [-]，范围 [0, 1] */
    dpc_f32_t adc_trig;        /* 建议的 ADC 触发点 [-]，范围 [0, 1]（单电阻采样用） */
    uint16_t  pwm_enable;      /* 应用层请求开 / 关 PWM */
    uint32_t  fault;           /* 故障字 */
} dpc_mc_out_f32_t;

dpc_status_t dpc_mc_init_f32     (dpc_mc_f32_t *mc, const dpc_mc_cfg_f32_t *cfg);
void         dpc_mc_fast_step_f32(dpc_mc_f32_t *mc, const dpc_mc_in_f32_t *in, dpc_mc_out_f32_t *out); /* PWM 中断 */
void         dpc_mc_slow_step_f32(dpc_mc_f32_t *mc);   /* 1~2 kHz：速度环、弱磁 */
void         dpc_mc_bg_step_f32  (dpc_mc_f32_t *mc);   /* 后台：状态机、参数更新 */
void         dpc_mc_cmd_speed_f32(dpc_mc_f32_t *mc, dpc_f32_t speed_rpm);
```

### 11.4 用户集成示例

```c
/* 用户代码：ADC 采样完成中断 */
DPC_RAMFUNC void ADC_IRQHandler(void)
{
    dpc_mc_in_f32_t  in;
    dpc_mc_out_f32_t out;

    bsp_read_phase_currents(&in.i_abc);      /* 用户 BSP：ADC → 安培 */
    in.vdc = bsp_read_vdc();
    in.sensor_valid = 0u;

    dpc_mc_fast_step_f32(&g_motor, &in, &out);

    bsp_pwm_set_duty(out.duty);             /* 用户 BSP：归一化 → 比较值 */
    bsp_pwm_enable(out.pwm_enable);
}
```

---

## 12. 工具链与验证体系

### 12.1 离线工具（tools/dpck_tools，Python）

| 功能 | 说明 |
|------|------|
| 补偿器设计 | 输入功率级参数（L、C、ESR、Vin、Vout、开关频率、采样延时）+ 目标穿越频率和相位裕度 → 计算 Type II / III 极零点 → 离散化（双线性 / 匹配极零点 / 带预畸变）→ 输出 2P2Z / 3P3Z 系数头文件 |
| PR / PLL / 滤波器设计 | 给出带宽和阻尼要求 → 离散系数 |
| 查表生成 | sin 表、NTC 表、MTPA / 弱磁表（由电机参数或有限元数据生成）、DAB TPS 优化表 |
| 黄金向量 | 用 numpy / scipy 写的参考实现生成输入输出向量，供 C 单测比对 |
| 结果可视化 | 仿真 CSV 曲线、FRA 波特图 |

依赖：`numpy`、`scipy`、`python-control`、`matplotlib`。

### 12.2 测试金字塔

```
                ┌──────────┐
                │   HIL    │  （可选，后期）Typhoon / RT-Box / dSPACE
               ┌┴──────────┴┐
               │    PIL     │  目标板运行：周期数、结果与主机一致性
              ┌┴────────────┴┐
              │     SIL      │  C 算法 + C 对象模型闭环：阶跃、负载突变、启停、故障注入
             ┌┴──────────────┴┐
             │  黄金向量测试    │  C 实现 vs Python 参考实现，逐点比对（容差按类型设定）
            ┌┴────────────────┴┐
            │     单元测试       │  Unity：边界、饱和、复位、参数检查、NaN 处理
            └──────────────────┘
```

- **单元测试**：主机上运行，框架推荐 Unity（纯 C，也能跑在目标板上）。覆盖率目标：L1/L2 语句覆盖 ≥ 90%，分支覆盖 ≥ 80%。
- **黄金向量**：浮点容差按相对误差设定（例如 `f32` 相对误差 1e-5），定点按 LSB 设定。
- **SIL 闭环仿真**：`sim/` 里用 C 实现平均模型和开关模型（RK4 或高倍过采样欧拉），控制算法按真实采样率离散运行，包括一拍计算延时和 PWM 更新延时。检查指标：超调、调节时间、稳态误差、THD。
- **仿真工具绑定**：把**同一份 C 代码**封装成 PLECS DLL 模块和 Simulink S-Function，电力电子工程师可以在自己熟悉的仿真环境里验证；这样仿真和产品代码完全一致，不存在"模型和代码不一致"的问题。
- **PIL**：每个平台一块参考板，测周期数并把结果和主机比对。

### 12.3 持续集成（GitHub Actions / GitLab CI）

1. 格式检查（clang-format）
2. 分层依赖检查（`tools/ci/check_layering.py`）
3. 多工具链编译（每个 defconfig 都编译，另加主机 allyesconfig 和随机配置）：
   - 主机：GCC、Clang、MSVC
   - Zynq-7000：Arm GNU Toolchain `arm-none-eabi-gcc`（`-mcpu=cortex-a9 -mfpu=vfpv3 -mfloat-abi=hard`）。CI 里直接用 Arm 官方工具链，不需要安装 Vitis
   - F2837x：TI C2000 CGT（EABI），C28x 和 CLA 分别编译。CGT 有 Linux 版本，可以放进 CI 容器
   - 第二梯队：Cortex-M、RISC-V（只编译）
4. 单元测试 + 黄金向量测试 + 覆盖率报告
5. SIL 回归（关键指标超出阈值即失败）
6. 静态分析：cppcheck + MISRA 插件、clang-tidy
7. 代码大小统计（每个模块 Flash/RAM 占用，防止体积回退）
8. **QEMU 跑 Zynq 单元测试**：QEMU 自带 Zynq-7000 机型（`xilinx-zynq-a9`），可以在 CI 里用模拟的 Cortex-A9 跑完整单元测试，验证真实目标编译器和 VFP 下的数值结果。C28x 没有可用的模拟器，靠板上 PIL 测试
9. Kconfig 检查（见 `DPCK_Kconfig.md` 第 12 节）

### 12.4 性能基准

每个热点函数在每个目标平台上都有执行时间记录（`benchmark/`），发版时更新。下面是建议的参考指标（**都是需要实测校准的目标值，不是已测数据**）：

| 函数 | F28377S 目标（200 MHz，RAM 执行，TMU 后端） | Zynq-7000 目标（Cortex-A9，代码在 OCM） |
|------|------------------------------------------|---------------------------------------|
| PI | < 25 周期 | 首次实测后确定基线 |
| 2P2Z（两段式，立即部分） | < 12 周期 | 同上 |
| sincos | < 15 周期 | 同上 |
| Clarke + Park | < 30 周期 | 同上 |
| SVPWM（min-max） | < 50 周期 | 同上 |
| 完整 FOC 电流环（含 SMO） | < 4 µs | < 2 µs，**并记录最坏情况抖动** |

> Cortex-A9 有 Cache、分支预测和乱序发射，平均值不能代表最坏情况。Zynq 上的基准必须同时记录最小、平均、最大执行时间，并在 Cache 冷启动（每次测量前清 Cache）和热状态两种条件下分别测量。

---

## 13. 文档体系

| 文档 | 内容 |
|------|------|
| API 参考 | Doxygen 自动生成，每个函数注明：调用上下文（快速 / 慢速 / 后台）、单位、取值范围、是否可重入、是否 CLA 安全 |
| 算法说明 | 每个算法一篇：原理、连续域模型、离散化方法、参数含义、整定方法、局限性、参考文献 |
| 应用指南 | 每个拓扑 / 电机应用一篇：系统框图、采样时序要求、BSP 需要做什么、调试步骤、常见问题 |
| 移植指南 | 新平台如何写 `port/`，需要提供哪些内联函数，如何跑验证 |
| 设计决策记录（ADR） | 每个重大设计决定一篇短文档（为什么选方案 C 的数值类型、为什么组合优于回调等），以后的人能看懂来龙去脉 |

---

## 14. 发布与版本

- **语义化版本** `MAJOR.MINOR.PATCH`；1.0 之前 API 可以变，1.0 之后 L1/L2 的 API 保持稳定。
- **发布形式**：
  - 源码发布（嵌入式用户最常用，直接加入工程）；
  - 可选二进制库（`.a` / `.lib`）+ 头文件，用于闭源商业交付。要按 内核 × 浮点 ABI（hard / softfp）× 编译器 分别提供，C2000 只提供 EABI 版本。
- **许可证**：Apache-2.0（详见决策记录 D6）。

---

## 15. 路线图（纵向切片优先）

> 原则：**每个里程碑都要有能上板闭环运行的东西**，而不是"某一层写完了"。

| 里程碑 | 内容 | 验收标准 |
|-------|------|---------|
| **M0 基础设施** | 目录骨架、Kconfig 体系（kconfiglib 封装、头文件 / 源文件清单生成、defconfig）、CMake 与工具链文件、编码规范工具配置、L0 全部（host / armv7a / c28x / c28x-cla）、Unity、CI 骨架（含 QEMU Zynq）、f64 生成器、`dpck_tools` 骨架、`sim/` 框架、CCS / Vitis 导出脚本 | 主机、Zynq、F2837x（含 CLA）全部 defconfig 在 CI 中编译通过；一个示例模块（PI）完成"参考实现 → 黄金向量 → 单测 → QEMU → 板上计时"全流程 |
| **M1 第一组纵向切片** | L1：trig、basic、angle、lpf1、biquad、transform、interp1d。L2：PI、2P2Z/3P3Z、ramp、softstart、SVPWM、死区补偿、adc_cal、thresh、fault。同时提供上述模块中的 **CLA 安全子集**（F28377S 上快速环路通常放在 CLA 上）。L3：**PMSM 有感 FOC（编码器）** + **Buck 电压模式 / 平均电流模式** | SIL 闭环通过；F28377S 上电流环分别在 C28x 和 CLA 上运行并验证；在你们的 Zynq-7000 板和 F28377S 板上闭环运行；执行时间达到目标 |
| **M2 电网与无感** | 开放 L1/L2 的 f64 版本（Zynq 有硬件双精度，提前到本阶段）。L2：SOGI-PLL、SRF-PLL、PR、notch、rms、power、zcd、ATO。L3：**单相 Boost PFC**、**SMO 无感 FOC + I/f 启动**、霍尔 FOC | PFC 的 PF 和 THD 指标达到设计值；无感从零速可靠启动 |
| **M3 隔离与并网** | L2：移相调制、PFM、burst、interleave、FRA。L3：**LLC**、**DAB（SPS/EPS）**、**图腾柱 PFC**、**三相并网逆变器**、磁链观测器、参数辨识（Rs/Ld/Lq/ψf）+ 自整定 | FRA 测出的波特图和仿真一致；电机自整定后可以直接闭环 |
| **M4 扩展** | 定点 `_q31/_q15` 热点内核；第二梯队平台移植（Cortex-M、F28003x、RISC-V）；MTPA / 弱磁；HFI；PSFB；MPPT；电池充电；ACIM V/f | M0+ 上定点 FOC 闭环运行 |
| **M5 v1.0** | API 冻结、文档完整、PLECS / Simulink 绑定、发布流程 | 对外发布 |
| **后续** | 三电平 / Vienna、构网型、CLLC、TPS 优化、EKF、重复控制、ADRC 推广、功能安全文档包 | 按需求排序 |

---

## 16. 主要风险与应对

| 风险 | 应对 |
|------|------|
| 抽象过度，热点路径变慢 | 热点函数一律内联；每个版本跑周期数基准，回退即报警 |
| 一开始就追求"全"，迟迟不能上板 | 坚持纵向切片；P2 的东西不进前三个里程碑 |
| 浮点 / 定点两套维护负担 | 定点只覆盖有限的热点内核；两种实现共用同一套黄金向量 |
| 仿真通过、上板不行 | SIL 模型必须包含采样延时、PWM 更新延时、ADC 量化、死区；早期就做 PIL |
| C2000 / CLA 的特殊限制导致返工 | M0 阶段就把 C2000 和 CLA 编译放进 CI，而不是最后再移植 |
| Zynq 上执行时间抖动大，控制环路不稳定 | 热点代码和数据放 OCM；控制核跑裸机；基准记录最坏情况；PWM 更新和 ADC 采样由 PL 同步触发 |
| Kconfig 依赖写错（漏 select / 错 select） | 遵守 K3 规则；CI 跑随机配置和 allyesconfig |
| 参考了不兼容许可证的代码 | 外部参考只看论文和公开文档，记录来源（见决策记录 D6） |
| 参数整定门槛高，用户用不起来 | `dpck_tools` 设计工具 + 电机自辨识 + FRA，"给参数就能算出系数" |

---

## 17. 建议的下一步

1. ~~先拍板四个决策~~：已在 `DPCK_Decisions.md` 中确定（D1–D8）。
2. 搭 M0 基础设施：目录骨架、Kconfig 体系、`dpc_types.h`、`dpc_compiler.h`、`dpc_config.h`、CMake 与工具链文件、CI。
3. 用 PI 控制器跑通"Python 参考 → 黄金向量 → C 实现 → 单测 → 主机 / QEMU Zynq / F2837x 编译 → 板上计时"的完整流程，以后每个算法都照这个模板做。
4. 开始 M1 纵向切片：PMSM 编码器 FOC + Buck 控制。
