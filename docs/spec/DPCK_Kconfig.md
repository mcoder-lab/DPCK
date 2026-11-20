# DPCK Kconfig 配置体系规划

> 版本：v1.0 日期：2026-11-18
> 对应决策：`DPCK_Decisions.md` D10。本文取代架构规划早期版本中"手工复制 `dpc_config_template.h`"的方案。

---

## 现行配置菜单（2026-11-19）

本节描述已经实现且通过自动测试的配置界面；文档下方保留的 v1.0 菜单规划含未实现的未来模块，不应当当成当前可选项。具体可选符号与依赖以 `Kconfig` 及各模块同目录 `Kconfig` 为准。

| 主菜单 | 可配置项目 |
|---|---|
| 平台与硬件后端 | 主机/Zynq/F28377S、CPU0/CPU1、trig backend、CLA、RAMFUNC/FASTDATA |
| L0 核心 | f64 CPU 精度（独立开关）、断言 |
| L1 基础算法 | 数学/三角/插值、LPF1/Biquad/Clarke/Park |
| L2 控制与观测 | PI/2P2Z/3P3Z/PR/Notch、SRF/SOGI PLL、ATO/SMO/Flux、FRA、Ramp/Softstart |
| L2 电力电子基础 | SVPWM/SPS/EPS/PFM/Burst/Interleave/死区、ADC/RMS/功率/ZCD、Threshold/Fault |
| L3 控制应用 | 有感及无感 FOC、Motor ID、Buck/桥式 Boost/图腾柱 PFC、DAB SPS/EPS、LLC、三相并网逆变；旧兼容预设（折叠） |
| 主机验证 | Unity、PI SIL 和 PI Benchmark（仅 Host 目标可见） |

**不再有顶层快速构建方案，也不为主菜单编序号。** 新工程直接在 L1/L2/L3 选择所需算法与应用，例如 `APP_BOOST_PFC=y` 仅自动选择其依赖。旧 M1/M2/M3 阶段标志集中在「L3 控制应用 → 旧配置兼容」折叠项，供历史 defconfig 和测试使用：例如 `M2_PFC=y` 仍累计包含 M1、M2.1、M2.2。现有 `DPC_CFG_*` 配置符号及默认值保持兼容。
M3.1 新模块均独立可选：`APP_DAB_SPS` 自动启用 PI、SPS、Softstart、Fault，但不会选择 M1/M2 累计阶段；`MOD_FRA`、`MOD_PFM`、`MOD_BURST` 和 `MOD_INTERLEAVE` 可按需要单独勾选。完整集成/独立裁剪示例见 `configs/host_m3_dab_defconfig`、`configs/host_m3_dab_only_defconfig`。
M3.2 已追加独立应用 `APP_DAB_EPS`（仅自动选择 SPS 与 EPS 调制）、`APP_LLC`、`APP_TOTEM_PFC`（仅自动选择所需 Boost PFC 核）、`APP_GRID_TIE`、`APP_MOTOR_ID`，并独立提供 `MOD_FLUX`。完整 M0–M3 兼容回归的 `M3=y` 配置见 `configs/host_m3_defconfig`，对应两核 Zynq 与 F28377S 配置均有 `*_m3_defconfig`。菜单保持分类显示，不增加顶层快速方案或数字序号。

保存界面将修改当前构建目录的 `.config`。用 `cmake --build <构建目录> --target exportdefconfig` 可安全输出到该目录的 `exported_defconfig`，不修改仓库内的 `configs/*_defconfig`；`savedefconfig` 会直接回写所选择的种子。最小配置按稳定分组排序，与菜单显示位置无关。有关操作、测试和平台限制见 [README 配置章节](../../README.md#配置与源码导出)。

---

## 1. 目标

1. **Kconfig 是整个库唯一的配置来源**。平台、精度、数学后端、代码段放置、调试选项、模块启用、模块容量参数，全部在 Kconfig 里配置。生成的头文件不允许手改。
2. **依赖自动处理**：用户打开"PMSM FOC"，它需要的 PI、Clarke/Park、SVPWM、sincos 等模块会自动选上。
3. **非法组合在配置阶段就被拦住**：例如在 Zynq 上选择 TMU 后端、在 F28377S 上给中断代码启用 f64，Kconfig 界面上就选不了或者会给出警告。
4. **同一套配置能驱动所有构建方式**：CMake、TI CCS 工程、Xilinx Vitis 工程、主机测试。
5. **每个工程 / 每个 CPU 核一份配置**，可以放进版本库管理和比对。

---

## 2. 工具选型

| 项目 | 选择 | 说明 |
|------|------|------|
| Kconfig 实现 | **kconfiglib**（纯 Python） | Windows、Linux 都能用，不依赖 Linux 内核的 C 语言工具和 make |
| 文本界面 | `menuconfig` | Windows 上需要额外安装 `windows-curses` |
| 图形界面 | `guiconfig` | 基于 Tkinter，Windows 上用起来更方便 |
| 封装脚本 | `tools/kconfig/dpc_kconfig.py` | 统一入口：加载 defconfig、生成头文件、生成源文件清单、保存 defconfig、检查 |
| 版本锁定 | `tools/requirements.txt` | 固定 kconfiglib 版本号 |

**为什么要自己写生成脚本，而不直接用 kconfiglib 自带的 `genconfig`：**

1. kconfiglib 默认生成的头文件**只定义值为 y 的符号，值为 n 的符号不定义**。而编码规范要求配置宏一律写成 `#if DPC_CFG_X` 并开启 `-Wundef`，所以必须把**每个布尔符号都生成为 0 或 1**，这样宏名拼错会直接编译报错，而不是被悄悄当成 0。
2. 需要同时生成源文件清单（给 CMake 和 IDE 工程用）。
3. 生成的文件头里要写入配置的来源（哪个 defconfig、生成时间、kconfiglib 版本），方便追溯。

**符号前缀**：Kconfig 文件里的符号名不带前缀（例如 `MOD_PI`），生成时统一加上 `DPC_CFG_`（例如 `DPC_CFG_MOD_PI`）。kconfiglib 支持用环境变量 `CONFIG_` 修改前缀，封装脚本里设置 `CONFIG_=DPC_CFG_`，这样 `.config` 文件和头文件里的名字完全一致。

---

## 3. 文件布局

```
dpck/
├── Kconfig                     # 根：只负责 source 下面各个 Kconfig，不定义符号
├── port/Kconfig                # 平台选择、硬件能力（隐藏符号）、数学后端、代码段放置
├── src/L0/core/Kconfig         # 精度、断言、调试、NaN 保护
├── src/L1/math/Kconfig         # L1 math 模块
├── src/L1/dsp/Kconfig          # L1 dsp 模块
├── src/L2/ctrl/controller/Kconfig # L2 控制器模块
├── src/L2/pe/Kconfig           # L2 pe 模块
├── src/L3/app/Kconfig          # L3（内部 source common / power / motor）
├── tools/Kconfig.host          # 测试、仿真、绑定、基准（只在主机平台可见）
├── configs/                    # 预置配置（defconfig），见第 7 节
└── tools/kconfig/
    ├── dpc_kconfig.py          # 封装脚本
    ├── templates/              # 头文件模板
    └── checks/                 # 配置规则检查（分层、命名、help 是否齐全）
```

**原则：每个 Kconfig 文件和它所配置的源码放在同一个目录**，看源码时就能找到它的配置项。

---

## 4. 符号命名规范

| 类别 | 前缀（Kconfig 中） | 示例 | 用户可见 |
|------|------------------|------|---------|
| 目标平台（choice） | `PLATFORM_` | `PLATFORM_ZYNQ7000`、`PLATFORM_F2837XS` | 是 |
| CPU 架构 | `ARCH_` | `ARCH_ARMV7A`、`ARCH_C28X` | 否（由平台 select） |
| 硬件能力 | `HW_HAS_` / `HW_` | `HW_HAS_FPU64`、`HW_HAS_TMU`、`HW_HAS_CLA`、`HW_WEAK_MEM_ORDER`、`HW_CHAR_16BIT` | 否 |
| 运行核 / 运行环境 | `CORE_` / `ENV_` | `CORE_CPU1`、`ENV_BAREMETAL` | 是 |
| 精度 | `PREC_` | `PREC_F64`、`PREC_Q31` | 是 |
| 数学后端（choice） | `BACKEND_<函数>_` | `BACKEND_TRIG_TMU`、`BACKEND_SQRT_HWFPU` | 是 |
| 代码段放置 | `SECT_` | `SECT_RAMFUNC_ENABLE`、`SECT_RAMFUNC_NAME` | 是 |
| 调试与安全 | `DEBUG_` / `SAFE_` | `DEBUG_ASSERT_LEVEL`、`SAFE_NAN_OUTPUT_GUARD` | 是 |
| L1/L2 模块 | `MOD_` | `MOD_PI`、`MOD_SVPWM` | 是 |
| L3 应用 | `APP_` | `APP_MC_FOC`、`APP_PWR_BUCK` | 是 |
| CLA 子集 | `CLA_MOD_` | `CLA_MOD_PI` | 是（仅 F2837x） |
| 模块容量参数 | `<模块名>_` | `PR_MAX_HARMONICS`、`SIN_LUT_SIZE` | 是 |
| 主机工具 | `HOST_` | `HOST_BUILD_TESTS`、`HOST_BUILD_PLECS` | 是（仅主机） |

**模块符号与源文件按约定对应，不手工维护清单**：

```
MOD_PI      ⇔  src/L2/ctrl/controller/dpc_pi_<精度>.c
APP_MC_FOC  ⇔  src/L3/app/motor/foc/dpc_mc_foc_<精度>.c
```

`DPC_CFG_MOD_PI = 1`、`DPC_CFG_PREC_F32 = 1` → 编译 `dpc_pi_f32.c`；`DPC_CFG_PREC_F64 = 1` → 同时编译 `dpc_pi_f64.c`（文件存在时）。CMake 和导出脚本都按这个约定生成源文件清单。

---

## 5. 菜单结构

```
DPCK 配置
│
├── 1 平台
│   ├── 目标平台（单选）
│   │   ├── 主机（x86-64 / ARM64；测试、仿真、工具绑定）
│   │   ├── Xilinx Zynq-7000（Cortex-A9）
│   │   ├── TI F2837xS（C28x 单核：F28377S 等）                ← 首批平台
│   │   ├── TI F2837xD（C28x 双核：F28377D / F28379D 等）       ← 第二梯队
│   │   └── ……（第二梯队平台，后续加入）
│   ├── [Zynq-7000] 运行核（单选）：CPU0 / CPU1
│   ├── [Zynq-7000] 运行环境（单选）：裸机或 FreeRTOS / Linux 用户态（仅慢速环和工具）
│   ├── [F2837xD]   运行核（单选）：CPU1 / CPU2（F2837xS 只有一个核，没有这一项）
│   ├── [F2837x]    启用 CLA 子集
│   └── （隐藏）ARCH_*、HW_HAS_*：由所选平台自动设置
│
├── 2 数值精度
│   ├── f32（固定启用，不可关闭）
│   ├── f64（Zynq 默认开启；F2837x 默认关闭，开启时提示"软件模拟，禁止在中断中使用"）
│   ├── q31（M4 阶段开放）
│   └── q15（M4 阶段开放）
│
├── 3 数学后端
│   ├── 三角函数后端（单选）：通用多项式 / 查表插值 / TMU [需 HW_HAS_TMU] / libm [仅主机]
│   ├── sin 查表点数（64 ~ 4096，必须是 2 的幂）[选查表插值时可见]
│   ├── 开方 / 除法后端（单选）：硬件 FPU 指令 / TMU [需 HW_HAS_TMU] / 通用
│   └── atan2 实现（单选）：多项式（快）/ 高精度多项式 / TMU [需 HW_HAS_TMU]
│
├── 4 代码段放置
│   ├── 启用 RAMFUNC 段
│   ├── RAMFUNC 段名（字符串；默认 F2837x：".TI.ramfunc"，Zynq：".dpc_fast_text"）
│   ├── 启用 FASTDATA 段（查表、热点实例放快速 RAM）
│   └── FASTDATA 段名（字符串；默认 Zynq：".dpc_fast_data"）
│
├── 5 调试与安全
│   ├── 断言等级（0 关闭 / 1 回调 / 2 回调后停机）
│   ├── L3 输出 NaN 保护（默认开启；关闭时给出警告）
│   ├── 非正规数（denormal）保护（默认开启）
│   ├── 数据记录器 scope
│   │   ├── 通道数（1 ~ 16）
│   │   └── 每通道深度（64 ~ 8192）
│   └── 运行时间统计钩子
│
├── 6 L1 基础算法
│   ├── math：basic、angle、trig、fastmath、interp1d、interp2d、poly、matrix、stat、fixed
│   └── dsp：lpf1、hpf1、biquad、notch、mavg、median、fir、goertzel、sdft、transform、symcomp、integrator、diff、kalman1
│       └── 容量参数：FIR 最大阶数、滑动平均最大窗口……
│
├── 7 L2 控制与电力电子组件
│   ├── ctrl/controller：pi、pid、2p2z、3p3z、pr、repetitive、deadbeat、adrc、smc、gainsched、ff
│   │   └── PR 最大谐波数（1 ~ 8）
│   ├── ctrl/ref：ramp、scurve、softstart、sinegen、prbs、chirp
│   ├── ctrl/observer：luenberger、ekf、dob
│   ├── ctrl/ident：fra、relay_tune
│   │   └── FRA 最大频点数（8 ~ 256）
│   ├── pe/sync：srfpll、sogi、spll_sogi、dsogi_pll、ddsrf_pll、sogi_fll、ato、zcd、freqmeas
│   ├── pe/modulation：spwm、svpwm、dpwm、thi、overmod、svpwm3l、phaseshift、pfm、burst、interleave、deadtime_comp、minpulse、dither
│   │   └── 交错最大相数（2 ~ 8）
│   ├── pe/measure：adc_cal、rms、power、thd、energy、ntc
│   └── pe/protect：thresh、i2t、derate、fault、plausibility
│       └── 故障字数量（1 ~ 4 个 32 位字）
│
├── 8 L3 应用
│   ├── 公共框架：fsm、seq、param_shadow、ratediv、scope
│   ├── 电源
│   │   ├── dcdc：buck、boost、buckboost、interleaved、4sw_buckboost、bidir、psfb、llc、cllc、dab、flyback
│   │   ├── acdc：pfc_boost、pfc_interleaved、pfc_totem、vienna、afe
│   │   ├── dcac：inv_1ph_offgrid、inv_1ph_grid、inv_3ph_grid、gfm、ups
│   │   └── energy：mppt、charger、soc
│   └── 电机
│       ├── FOC 核心、速度环、位置环、MTPA、弱磁、母线补偿、转矩模式
│       ├── 位置传感器：增量编码器、霍尔、旋变、Sin/Cos、绝对值编码器
│       ├── 无感：SMO、磁链观测器、扩展反电动势、高频注入、初始位置检测、启动策略、飞车启动
│       ├── 方波 BLDC、异步电机、电流采样、参数辨识、运动控制与补偿
│       └── 电机框架与保护
│
├── 9 CLA 子集 [仅 F2837x 且启用 CLA]
│   └── 每个 CLA 安全模块一个开关：pi、2p2z、3p3z、lpf1、transform、svpwm……（依赖对应 MOD_*）
│
└── 10 主机工具 [仅主机平台]
    ├── 构建单元测试、黄金向量测试
    ├── 构建 SIL 仿真
    ├── 构建 Python / PLECS / Simulink 绑定
    └── 构建性能基准
```

---

## 6. Kconfig 编写示例

### 6.1 平台选择（`port/Kconfig` 节选）

```kconfig
menu "平台"

choice PLATFORM
    prompt "目标平台"
    default PLATFORM_HOST

config PLATFORM_HOST
    bool "主机（x86-64 / ARM64）"
    select ARCH_HOST
    select HW_HAS_FPU32
    select HW_HAS_FPU64
    help
      在 PC 上运行：单元测试、闭环仿真、PLECS/Simulink/Python 绑定。

config PLATFORM_ZYNQ7000
    bool "Xilinx Zynq-7000（Cortex-A9）"
    select ARCH_ARMV7A
    select HW_HAS_FPU32
    select HW_HAS_FPU64
    select HW_HAS_NEON
    select HW_WEAK_MEM_ORDER
    help
      Cortex-A9 + VFPv3（硬件双精度）。控制环路应运行在裸机或 FreeRTOS 上；
      Linux 用户态只适合慢速环和工具。PWM、ADC 接口和硬件快速保护在 PL 侧实现。

config PLATFORM_F2837XS
    bool "TI F2837xS（C28x 单核）"
    select ARCH_C28X
    select HW_HAS_FPU32
    select HW_HAS_TMU
    select HW_HAS_CLA
    select HW_HAS_VCU2
    select HW_CHAR_16BIT
    help
      F28377S 等。单核 C28x + FPU32（只有单精度硬件）+ TMU + VCU-II + 一个 CLA。
      没有 FPU64：f64 为软件模拟，禁止在中断中使用。只支持 EABI。

endchoice

# ---- 隐藏符号：硬件能力，只能被平台 select，用户不可见 ----
config ARCH_HOST
    bool
config ARCH_ARMV7A
    bool
config ARCH_C28X
    bool
config HW_HAS_FPU32
    bool
config HW_HAS_FPU64
    bool
config HW_HAS_TMU
    bool
config HW_HAS_CLA
    bool
# ……

endmenu
```

### 6.2 数学后端（受硬件能力约束）

```kconfig
choice BACKEND_TRIG
    prompt "三角函数后端"
    default BACKEND_TRIG_TMU if HW_HAS_TMU
    default BACKEND_TRIG_POLY

config BACKEND_TRIG_POLY
    bool "通用多项式近似"
    help
      所有平台可用。最大误差约 1e-6 量级（取决于多项式阶数），执行时间固定。

config BACKEND_TRIG_LUT
    bool "查表 + 线性插值"

config BACKEND_TRIG_TMU
    bool "TI TMU 硬件指令"
    depends on HW_HAS_TMU

endchoice

config SIN_LUT_SIZE
    int "sin 查表点数（必须是 2 的幂）"
    depends on BACKEND_TRIG_LUT
    range 64 4096
    default 512
    help
      表越大精度越高，占用越多 Flash/RAM。512 点 + 线性插值的误差约在 2e-5 量级。
      是否为 2 的幂由 dpc_config_check.h 在编译期检查。
```

### 6.3 模块与依赖（`src/L2/ctrl/controller/Kconfig`、`src/L3/app/motor/Kconfig` 节选）

```kconfig
config MOD_PI
    bool "PI 控制器"
    help
      并联型 PI，支持钳位法 / 反算法抗积分饱和、积分冻结、预置值无扰切换。
      对应源文件：src/L2/ctrl/controller/dpc_pi_<精度>.c

config APP_MC_FOC
    bool "PMSM 磁场定向控制（FOC）核心"
    select MOD_PI
    select MOD_TRANSFORM
    select MOD_SVPWM
    select MOD_TRIG
    select MOD_ANGLE
    select MOD_DEADTIME_COMP
    help
      dq 电流环 + 解耦前馈 + 电压极限圆 + SVPWM + 死区补偿。
      角度由外部输入（编码器 / 霍尔 / 观测器），与角度来源解耦。
```

---

## 7. 预置配置（configs/）

| 文件 | 用途 |
|------|------|
| `host_test_defconfig` | 主机：打开全部模块和 f64，构建单元测试和黄金向量测试（CI 主配置） |
| `host_sim_defconfig` | 主机：打开 SIL 仿真和绑定 |
| `zynq7000_cpu1_baremetal_defconfig` | Zynq-7000 CPU1 裸机控制核（AMP 时 CPU0 跑 Linux） |
| `zynq7000_cpu0_baremetal_defconfig` | Zynq-7000 单核裸机 |
| `f2837xs_defconfig` | F28377S：C28x + CLA |
| `f2837xs_motor_defconfig` | 示例：F28377S 电机应用的最小配置（只打开 FOC 需要的模块） |
| `f2837xs_power_defconfig` | 示例：F28377S 电源应用的最小配置 |

**规则**

1. defconfig 文件只保存和默认值不同的项（用 `savedefconfig` 生成），不手工编辑。CI 会把每个 defconfig 加载再保存一次，内容变了就失败。
2. 多核芯片每个核一份配置：Zynq 的 CPU0 和 CPU1 分别构建，分别生成头文件（以后加入双核 C2000 时同理）。F28377S 是单核，只有一份配置。
3. CLA 使用所属 CPU 的配置（F28377S 上就是唯一的那份配置），通过"CLA 子集"菜单选择要编译进 CLA 的模块。

---

## 8. 生成流程

```
configs/xxx_defconfig
        │  dpc_kconfig.py defconfig
        ▼
build/xxx/.config  ◄──── menuconfig / guiconfig 修改
        │                      │ savedefconfig
        │                      ▼
        │               configs/xxx_defconfig（回写，提交版本库）
        │
        └─ dpc_kconfig.py generate ─► build/xxx/generated/L0/core/dpc_autoconf.h
                                       build/xxx/generated/dpc_sources.cmake
                                       build/xxx/generated/dpc_sources.txt
                                       build/xxx/generated/dpc_sources_cla.txt
```

**常用命令（规划）**

```bash
# CMake 方式：一条命令完成配置和生成
cmake -B build/zynq -DDPC_DEFCONFIG=zynq7000_cpu1_baremetal_defconfig \
      -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/arm-cortex-a9-none-eabi.cmake
cmake --build build/zynq --target menuconfig       # 修改配置
cmake --build build/zynq --target savedefconfig    # 回写 defconfig
cmake --build build/zynq                           # 编译出 libdpck.a

# 不用 CMake 时（例如 CCS 工程）
python tools/kconfig/dpc_kconfig.py defconfig configs/f2837xs_defconfig -o build/f28
python tools/kconfig/dpc_kconfig.py guiconfig -o build/f28
python tools/export/dpc_export.py -c build/f28/.config -o <你的 CCS 工程>/dpck
```

---

## 9. 头文件链

```
库中所有源文件 ──#include──► L0/core/dpc_config.h      （固定文件，提交版本库）
                                   │
                                   ├─#include─► L0/core/dpc_autoconf.h （构建时从 generated/ 查找）
                                   └─#include─► dpc_config_check.h   （固定文件：编译期一致性检查）
```

- **库代码只包含 `dpc_config.h`**，不直接包含 `dpc_autoconf.h`。
- `dpc_autoconf.h` 找不到时，`dpc_config.h` 用 `#error` 给出明确提示："请先运行 Kconfig 生成配置头文件"。
- `dpc_config_check.h` 做第二道检查，防止有人手改了生成文件，或者生成文件和构建工具链不一致。例如：
  - 选择了 TMU 后端，但编译器不是 C2000 或者没有开启 `--tmu_support`；
  - 打开了 f64，但 `double` 不是 64 位；
  - `SIN_LUT_SIZE` 不是 2 的幂；
  - Kconfig 里的平台和编译器预定义宏对不上（例如配置是 Zynq，但实际用 cl2000 编译）。

`dpc_autoconf.h` 生成示例：

```c
/* 本文件由 tools/kconfig/dpc_kconfig.py 生成，请勿手工修改。
 * 来源：configs/f2837xs_defconfig  生成时间：……  kconfiglib：…… */
#define DPC_CFG_PLATFORM_F2837XS      1
#define DPC_CFG_PLATFORM_ZYNQ7000     0
#define DPC_CFG_HW_HAS_TMU            1
#define DPC_CFG_HW_HAS_FPU64          0
#define DPC_CFG_PREC_F64              0
#define DPC_CFG_BACKEND_TRIG_TMU      1
#define DPC_CFG_SECT_RAMFUNC_NAME     ".TI.ramfunc"
#define DPC_CFG_MOD_PI                1
#define DPC_CFG_PR_MAX_HARMONICS      4
/* …… 每个布尔符号都有定义，值为 0 或 1 */
```

---

## 10. 与各种构建方式的集成

| 构建方式 | 平台 | 集成方法 |
|---------|------|---------|
| CMake | 主机、Zynq、F2837x | `add_subdirectory(dpck)` 或 `find_package(dpck)`；通过 `DPC_DEFCONFIG` 或 `DPC_CONFIG_FILE` 指定配置 |
| Xilinx Vitis（统一 IDE，应用工程基于 CMake） | Zynq | 应用工程的 CMakeLists 里直接 `add_subdirectory(dpck)` |
| Xilinx Vitis Classic / SDK | Zynq | 用 `dpc_export.py` 导出源码包加入工程；或链接 CMake 编出的 `libdpck.a` |
| TI CCS | F2837x | 用 `dpc_export.py` 导出源码包（C28x 和 CLA 源文件分开列出）；或链接 CMake 编出的 `dpck.lib` |

**两种交付方式**

| 方式 | 优点 | 适合 |
|------|------|------|
| A. 源码导出（推荐开发阶段） | 可单步调试、可内联、可按工程设置优化 | 开发、调试 |
| B. 预编译静态库 | 编译快、版本固定 | 量产、多个工程共用 |

不论哪种方式，**生成的 `dpc_autoconf.h` 都必须和库的编译配置一致**。导出脚本会把生成头文件和源码一起导出，并在其中记录配置的哈希值；`dpc_version.h` 提供 `dpc_config_hash()`，可以在运行时打印出来核对。

---

## 11. Kconfig 编写规则

| # | 规则 | 原因 |
|---|------|------|
| K1 | 每个用户可见的选项都必须有**中文 help**：作用、对资源的影响、对应的源文件 | 配置界面就是文档 |
| K2 | 每个 `int` 选项都必须有 `range` 和 `default` | 防止非法值 |
| K3 | **只 `select` 没有 `depends on` 的符号**（普通模块符号）。依赖平台能力的选项（后端等）用 `depends on`，不能被 select | Kconfig 的 `select` 会无视被选符号的依赖，强行打开，是最常见的配置错误来源 |
| K4 | **上层可以 select 下层，下层不能引用上层的符号**；L1 的 Kconfig 里不能出现 `MOD_` 以外的 L2/L3 符号 | 和代码的分层规则一致，CI 检查 |
| K5 | 模块默认关闭（`default n`），由 defconfig 打开 | 默认最小，用多少开多少 |
| K6 | 硬件能力符号一律隐藏（没有 prompt），只能由平台 select | 用户不能"假装"有硬件 |
| K7 | 字符串类型只用于段名；不用字符串表示枚举，枚举用 `choice` | 可以检查 |
| K8 | 每个 Kconfig 文件和对应源码放在同一目录 | 便于查找 |
| K9 | 符号名与源文件名按第 4 节约定对应 | 自动生成源文件清单 |
| K10 | 改变已有符号的名字或含义视为 API 变更，记入 CHANGELOG | defconfig 兼容性 |

---

## 12. CI 中的配置检查

| 检查 | 内容 |
|------|------|
| 每个 defconfig 都能构建 | 第一梯队平台全部 defconfig 编译通过 |
| `allyesconfig`（主机） | 所有模块同时打开也能编译、测试通过 |
| `allnoconfig` | 什么都不开时 L0 仍能编译 |
| 随机配置（主机） | 每次 CI 随机生成若干配置并编译（用 kconfiglib API 写的脚本），用来发现漏写的 `select` 依赖 |
| defconfig 规范化 | 加载再 `savedefconfig`，内容不能变 |
| 规则检查 | K1–K4、K6、K9 自动检查 |
| 头文件一致性 | 用每个 defconfig 生成的 `dpc_autoconf.h` 编译 `dpc_config_check.h` |
