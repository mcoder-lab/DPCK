# ARM Cortex-M (STM32G4 / F4 / H7) 移植与集成指南

本文档面向 **ARM Cortex-M4F / Cortex-M7F 硬浮点微控制器**（典型代表：**STM32G474 / STM32F407 / STM32F446 / STM32H743 / STM32H723**），涵盖内核 FPU 配置、DPCK Studio 一键导出、CMake / STM32CubeIDE / Keil / IAR 集成方法以及高速内存与周期测量实践。

---

## 1. 支持的内核规格与编译选项

DPCK 的 Cortex-M 移植层位于 `port/cortex_m/`，通过 Kconfig `PLATFORM_CORTEX_M` 启用，并根据子选项 `CORTEX_M_CORE` 自动匹配 FPU 与双精度能力：

| Kconfig 子选项 | 典型芯片 | GCC / ArmClang 编译标志 | 硬件双精度 (`ENABLE_F64`) |
|---|---|---|---|
| `CORTEX_M_M4F`（默认） | STM32G474 / STM32F407 / F446 | `-mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard` | 否（默认关闭，保持纯 f32 硬件单精度） |
| `CORTEX_M_M7F_DP` | STM32H743 / STM32H723 / H750 | `-mcpu=cortex-m7 -mthumb -mfpu=fpv5-d16 -mfloat-abi=hard` | **是**（默认开启硬件双精度 f64） |
| `CORTEX_M_M7F_SP` | STM32F746 / 单精度 M7 | `-mcpu=cortex-m7 -mthumb -mfpu=fpv5-sp-d16 -mfloat-abi=hard` | 否（单精度 FPU） |

### 关键架构特性

- **内联多项式三角后端（默认）**：`PLATFORM_CORTEX_M` 默认选择 `BACKEND_TRIG_POLY`，在 Cortex-M4F/M7F 上无需调用慢速 `libm` 的 `sinf/cosf`，可在数十个周期内以确定性耗时完成联合 `sincos` 计算。
- **内存排序屏障**：`port/cortex_m/dpc_barrier.c` 提供 `dmb sy` 数据内存屏障与编译器屏障，兼容 GCC、Clang / Keil AC6 与 IAR EWARM。
- **高速内存段（`DPC_RAMFUNC`）**：开启 `SECT_RAMFUNC_ENABLE=y` 后，默认段名为 `.RamFunc`——与 **STM32CubeIDE / CubeMX 官方链接脚本无缝兼容**；用户也可在 Kconfig 中自定义为 `.ccmram`（STM32G4/F4 CCM SRAM）或 `.itcmram`（STM32H7 零等待 ITCM RAM）。
- **编译期安全校验**：`L0/core/dpc_config_check.h` 自动校验目标架构与硬浮点 ABI，若误用软浮点（`-mfloat-abi=soft`）或为单精度 FPU 错误选择了 `CORTEX_M_M7F_DP`，编译期立即报错拦截。

---

## 2. 推荐方式：使用 DPCK Studio 一键导出 STM32 工程包

1. 双击仓库根目录的 `DPCK_Studio.bat`；
2. 第 1 步点击 **STM32 / Cortex-M (CubeIDE)**，从 5 套官方预设中快速起步：
   - `cortex_m4f_all_defconfig`：STM32G4 / F4 全量推荐（f32 + POLY + `.RamFunc`）
   - `cortex_m7f_all_defconfig`：STM32H7 全量推荐（f32 + 硬件 f64 + `.RamFunc`）
   - `cortex_m4f_foc_defconfig`：STM32 电机 FOC 专项（FOC + SMO + MTPA/FW + BLDC + Q15/Q31）
   - `cortex_m4f_power_defconfig`：STM32 数字电源专项（Buck + PFC + DAB + LLC + FSM）
   - `cortex_m4f_defconfig`：精简入门版（仅核心 PI）
3. 第 2 步可直接用快捷开关切换 **MCU 内核（M4F / M7F DP / M7F SP）**、**双精度 f64** 与 **`.RamFunc`**，或打开 `guiconfig` 精细裁剪；
4. 第 3 步导出 **ARM Cortex-M / STM32 工程包**（支持自动检测 STM32CubeIDE 内置或独立安装的 `arm-none-eabi-gcc` 并一键试编译 `libdpck.a` 验证）。

导出包自带：
- `dpck/`（裁剪后的 `include/`、`src/`、`port/cortex_m/`、已生成的 `dpc_autoconf.h` 及 `dpck_sources.cmake`）
- `src/dpck_stm32_app.h` & `src/dpck_stm32_app.c`（零 HAL 依赖的 `dpck_stm32_init()` / `dpck_stm32_fast_isr_step()` 接入骨架）
- `cmake/arm-cortex-m.cmake` 与 `CMakeLists.txt`（既可独立构建 `libdpck.a`，也可 `add_subdirectory()` 嵌入 CubeMX CMake 工程）
- `.settings/org.eclipse.core.resources.prefs`（STM32CubeIDE UTF-8 默认编码）
- `keil_iar/dpck_keil_iar_filelist.txt`（Keil MDK-ARM AC6 / IAR EWARM 头文件、编译选项与源文件清单）

---

## 3. 各 IDE 集成要点

### 3.1 STM32CubeIDE（Eclipse / GCC）

1. 将导出的 `dpck/`（及可选的 `src/dpck_stm32_app.c/.h`）复制到 CubeIDE 工程目录；
2. 在工程 `Properties -> C/C++ Build -> Settings` 中：
   - **Include paths**：添加 `../dpck/include`（及 `../src`）；
   - **MCU Settings**：确认 Floating-point ABI 选择 **Hardware implementation (`-mfloat-abi=hard`)**；
   - **C Compiler**：开启 C99（`-std=c99` 或 `-std=gnu99`），推荐优化 `-O2` / `-O3` 与 `-fno-math-errno`；
   - **Linker Libraries**：确认链接数学库 `m`。
3. 工程字符编码建议在 `Resource -> Text file encoding` 中设为 **UTF-8**（不修改源文件字节）。

### 3.2 STM32CubeMX + CMake / VS Code / CLion

在主工程 `CMakeLists.txt` 中二选一接入：

```cmake
# 方式 A：作为子目录静态库引入
add_subdirectory(dpck_stm32_app)
target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE dpck::dpck)

# 方式 B：直接并入主目标源码
include(dpck/dpck_sources.cmake)
target_sources(${CMAKE_PROJECT_NAME} PRIVATE ${DPCK_SOURCES})
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE ${DPCK_INCLUDE_DIRS})
```

### 3.3 命令行直接交叉编译静态库

```sh
# STM32G4 / STM32F4 (Cortex-M4F)
cmake -S . -B build/stm32g4 -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/arm-cortex-m4f-none-eabi.cmake \
  -DDPC_DEFCONFIG=cortex_m4f_all_defconfig
cmake --build build/stm32g4

# STM32H7 (Cortex-M7F 双精度 FPU)
cmake -S . -B build/stm32h7 -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/arm-cortex-m7f-none-eabi.cmake \
  -DDPC_DEFCONFIG=cortex_m7f_all_defconfig
cmake --build build/stm32h7
```

### 3.4 Keil MDK-ARM (AC6) 与 IAR EWARM

- **Keil MDK-ARM**：推荐使用 **Arm Compiler 6 (armclang)**，勾选 `C99 Mode`，FPU 选择 `Single Precision`（G4/F4）或 `Double Precision`（H7），编辑器编码设为 UTF-8，按 `keil_iar/dpck_keil_iar_filelist.txt` 添加头文件目录与源文件。
- **IAR EWARM**：Language 选 `C99`，启用对应 VFPv4/VFPv5 硬件浮点，`port/cortex_m/dpc_barrier.c` 与 `dpc_compiler.h` 已内置 `__ICCARM__` 适配。

---

## 4. 使用 DWT 精确测量实板 CPU 周期

在 STM32G4 / F4 / H7 上，可使用 ARM CoreSight DWT 硬件周期计数器实现单周期精度耗时测量：

```c
/* 初始化一次（在 main() 中） */
CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
DWT->CYCCNT       = 0u;
DWT->CTRL        |= DWT_CTRL_CYCCNTENA_Msk;

/* 在快环 ISR 前后采样 */
uint32_t t0 = DWT->CYCCNT;
dpc_f32_t u = dpck_stm32_fast_isr_step(v_ref, v_fbk);
uint32_t cycles = DWT->CYCCNT - t0;
```

> 在 STM32G474（170 MHz）或 STM32H7（480 MHz）上，推荐将快环 ISR 与核心 DPCK 函数放入 CCMRAM / ITCMRAM（通过 `DPC_RAMFUNC`），以消除 Flash 等待周期和总线竞争抖动。

---

## 5. 硬件安全边界

DPCK 仅计算控制量与软件级故障锁存位。接入真实功率变换器或电机逆变器前，必须在硬件层独立配置 **TIM1 / TIM8 / HRTIM 硬件死区、BKIN / BKIN2 硬件比较器刹车封波** 以及隔离采样与过压/过流保护电路。
