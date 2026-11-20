# L0 基础类型、数值策略、数学后端与运行契约（B1）

> 基于 `docs/spec/DPCK_Decisions.md` D1–D13、`docs/spec/DPCK_Coding_Standard.md` 第 5、6、9、10、11 章及 `docs/spec/DPCK_Kconfig.md`。
> 本文描述 L0 提供的**通用基础能力**，不是 L3 功率驱动或功能安全设计。和决策记录冲突时以最新 D 条款为准。

## 1. 目标、对象与计算环境

L0 约束 ABI、编译器、Kconfig、数学后端、调试断言、状态数值策略、CPU 排序屏障和版本。它既不定义电机/变流器的物理量计算，也不进行硬件寄存器写入。本轮只维护现有 Host、Zynq-7000 和 F28377S C28x/CLA。

`dpc_types.h` 的编译期断言要求 `CHAR_BIT` 为 8 或 16，`dpc_f32_t` 必须为 IEEE binary32（指数/尾数由 `FLT_*` 校验）、CPU `dpc_f64_t` 必须为 binary64；`dpc_q15_t`、`dpc_q31_t` 与 `dpc_status_t` 必须分别为 16、32 和 16 位。所有 `sizeof` 与位数的关系使用 `CHAR_BIT`，不能把 C28x 的 16 位字节误当 8 位字节。

`dpc_compiler.h` 定义 C99 内联、强制内联、段放置、对齐、限制别名、分支预测和编译期断言。外部链接语义不能误用普通 C99 `inline`；热点函数使用 `DPC_STATIC_INLINE` / `DPC_FORCE_INLINE`。该文件是编译器扩展的合法封装边界（DEV-03/DEV-04），不得在 L1–L3 添加平台宏。

## 2. 可配置的非正规数状态清理

Kconfig 增加 `SAFE_DENORMAL`（生成 `DPC_CFG_SAFE_DENORMAL`，默认 1）。`include/L0/core/dpc_numeric.h` 提供：

| 精度 | API | 阈值 | 调用环境 |
|---|---|---|---|
| f32 | `dpc_flush_tiny_f32(value)` | `DPC_TINY_F32 = 1.0e-30f` | CPU/CLA（CLA 输入必须有限） |
| f64 | `dpc_flush_tiny_f64(value)` | `DPC_TINY_F64 = 1.0e-300` | CPU，不用于 CLA/快速 F28377S 软件双精度路径 |

两种阈值均为各自 IEEE 格式的**正规正数**。其数值选在最小正规数之上，既避免出现真正的非正规运算，也为平台 FTZ 差异保留额外裕量；这是一种控制状态的工程策略，**并非 IEEE 的全局模式开关，也不等价于“仅仅清除 subnormal”**。在待计算物理量可能天然低于阈值时不得未经分析直接启用。

启用时严格按：

```text
if (-DPC_TINY_PREC < state && state < DPC_TINY_PREC):
    state = +0
else:
    state = state
```

判定为严格小于，阈值本身和超阈值输入不变；±0 统一到 +0。关闭开关则直接返回原值。这个 API 只应当在有衰减趋势的滤波器、积分器泄放状态和观测器内部状态**完成本拍计算后**调用，不能偷偷改变一般数学函数的结果，也不用于对原始 ADC 数据进行无条件裁剪。

CPU 路径先以 `dpc_isfinite_f32/f64` 排除 NaN/Inf，避免开启浮点异常陷阱时执行无序浮点比较：非有限输入原样返回，让上层按契约识别故障。CLA 快速路径为降低开销要求调用方保证输入有限；它不承担无效测量保护。所有 L1/L2 有衰减状态的逐拍接入和长期漂移测试，属于 B3/B6 等相应模块的验收任务，**B1 不声称自动覆盖已有滤波器和观测器**。

## 3. 数学后端的定义域与误差

`dpc_port_sin_f32(angle)` 和 `dpc_port_sin_f64(angle)` 接受**有限**弧度 `angle ∈ [-π, π]`。前者由 Kconfig 唯一选择 libm、11 阶固定多项式或 C28x TMU，后者是 CPU 的 libm 后端。CLA 的 f32 正弦使用固定阶多项式。

多项式先将 `[-π,π]` 折叠到 `[-π/2,π/2]`，然后按 Horner 求值：

```text
sin(x) ≈ x + x³ · (-1/3! + x²·(1/5! + x²·(-1/7! + x²·(1/9! - x²/11!))))
```

13 次项的 Taylor 截断绝对值在 `[-π/2,π/2]` 内不超过 `(π/2)^13 / 13!`；f32 舍入误差另外存在。本阶段用 Python 的 `math.sin` 参考和 33 点黄金向量验证**绝对误差 ≤1e-6**。这不构成任意平台 TMU 或 libm 的严格全域正确舍入证明；硬件后端仍须按目标板验证性能与数值结果。

`dpc_port_sqrt_f32/f64(value)` 要求**有限且非负**，`dpc_port_rsqrt_f32/f64(value)` 要求**正、有限、结果可表示**。任意越界角度、负数开方、NaN/Inf 输入属于调用者违反执行契约；这些实时数学入口不暗中调用 `isfinite`/限幅，也不承诺失效输入时的数值行为。数值异常检测和参数拒绝应当在初始化、慢速环或上层边界完成。

黄金向量参考由 `tools/dpck_tools/ref/L0/core/backend.py` 生成至 `test/golden/L0/core/dpc_l0_vectors.h`；分别包含按 binary32 舍入过的角度/开方输入与独立 binary64 参考，覆盖正弦两端、四象限、开方零点、很小正规值和高动态范围。另有 4097 点 f32 正弦多项式密集扫描，用于加密验证插值区间和转折点误差。不得手工更改黄金向量。

## 4. 初始化、配置、断言及版本

`L0/core/dpc_config.h` 是配置唯一入口，Kconfig 生成 `dpc_autoconf.h`；`dpc_config_check.h` 的编译期检查包括：恰好一个目标平台、恰好一个三角后端、保护开关为 0/1、断言等级为 0–2、TMU 仅在 F28377S 配置及已有的 C28x EABI/FPU/TMU/CLA、Zynq VFP 约束。非法组合不依赖运行时检测。

`DPC_ASSERT` 等级通过 `DEBUG_ASSERT_LEVEL` 配置：0 **不求值**被断言条件；1 仅在断言为假时调用 BSP 的 `dpc_assert_failed(file,line)`；2 回调后无限停在故障现场。断言只用于编程错误，不用于传感器故障或过流保护。等级 2 的故意失败不可在自动化正常测试中执行；矩阵检查成功路径和等级 1 的可计数失败回调。

`dpc_version_get()` 把三段静态版本号编码为 `0x00MMmmpp`，即 `major << 16 | minor << 8 | patch`，每段 8 位。现有 `dpc_config_hash()` 返回 64 位十六进制字符表示的 SHA-256 配置标识（64 字符加零结束），用于匹配目标的配置**标识**，不能替代二进制兼容性评审或安全签名。项目版本 `0.1.0` 不在 B1 因内部新功能而改为 `1.0.0`。

## 5. CPU 屏障及并发边界

`DPC_MEM_BARRIER()` 与 `DPC_COMPILER_BARRIER()` 保持现有实现：Host 使用编译器/原子栅栏，Zynq-A9 使用 `dmb ish` 与编译器屏障，C28x 使用已有编译单元约束与 NOP。它们只约束排序，**不是锁、原子发布协议、跨核 Cache 一致性、DMA 同步或硬件安全栅栏**。实例仍由一个执行上下文独占写入；跨 CPU/CLA/ISR 的握手协议需要应用/BSP 独立验证。B1 的 Host 测试能检查接口可编译、可执行，但不能证明真实硬件上的内存时序和原子性。

## 6. 参考、验证与限制

- `test/unit/L0/core/test_dpc_l0.c`：类型位宽、状态码、版本/哈希、f32/f64 finite、状态阈值、黄金向量、SQRT/RSQRT、分支预测/屏障/断言；开启 Unity 双精度断言避免 f64 断言被隐式跳过。
- `tools/ci/check_l0_matrix.py`：Host 完整 24 配置组合（两 trig 后端 × 两 denormal 模式 × f64 两态 × 三断言等级），逐次构建、开启浮点异常陷阱，执行 `l0_core`。
- 原有 M0–M3 回归、C99/C++ 公共头、B0 的 33 独立 L1/L2 模块构建及 f32/f64 导出在 B1 全部复核。
- 硬件 TMU 误差、A9 弱序时序、C28x CLA 真机正确性、真实目标板 WCET、MISRA 静态分析与人工评审为独立证据；缺少工具或板卡时不得标为“已验证”。测试通过不等于硬件安全认证。

## 7. 参考资料

1. `docs/spec/DPCK_Decisions.md` D2、D3、D5、D8、D9、D10、D12、D13。
2. `docs/spec/DPCK_Coding_Standard.md` 第 5、6、8–13 章。
3. IEEE 754 binary32/binary64 浮点数格式、正规数/非正规数概念。
4. C99 标准：`<float.h>`、`<math.h>`、`<stdint.h>`。
5. `tools/dpck_tools/ref/L0/core/backend.py` 的 Python 标准 `math` 函数参考。
