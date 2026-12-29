# 3. 配置裁剪与工程集成

从 DPCK Studio 导出工程，或直接使用 Kconfig 和命令行工具，都从同一份配置生成头文件与源码清单。配置和导出需要 **Python 3.10+**。如果使用 CMake 构建，还需要 **CMake 3.20+** 和目标平台的编译器。

---

## 3.1 安装工具依赖（首次使用）

在仓库根目录运行以下命令，安装 Kconfig 解析库和当前平台所需的终端依赖。

```sh
python -m pip install -r tools/requirements.txt
```

### 用 DPCK Studio 配置 F28377S 全桥 LLC

图形界面需要可用的 Tk 环境。Windows 用户双击仓库根目录的 `DPCK_Studio.bat`。使用 Bash 时，运行 `PYTHONPATH=tools python -m dpck_tools.studio`。

1. 在「新建工程」中选择 **TI F28377S (CCS)**。示例目录共 42 项，工作台按平台筛选。该平台在未设置搜索或分类条件时显示 34 项。
2. 在「工程示例」中搜索 `board_f28377s_llc_fb` 并选择全桥 LLC 示例。右侧依赖树按层级列出模块、启用状态和依赖来源。窗口较窄时，可用列表底部的滚动条查看完整说明。
3. 从空白配置开始时，点击「仅按此示例配置」。这会清除示例之外的模块。若要保留当前选择，请改用「补齐缺失依赖」。
4. 确认示例所需的 **14 个模块** 全部启用（L3 6 个、L2 7 个、L1 1 个）。在左侧检查导出格式、工程名称和保存位置，再点击「一键导出工程」。

已有工程需要变更模块时，切换到「无损更新已有工程」，选择先前导出的工程目录。该模式更新 DPCK 库与构建清单，保留 `src/` 中的用户源码。使用 Bash 时也可以运行 `PYTHONPATH=tools python -m dpck_tools.studio --update <工程目录>`。

---

## 3.2 用 Kconfig 图形界面按需裁剪

DPCK 以 Kconfig 为**唯一配置源**，会自动生成 `generated/L0/core/dpc_autoconf.h` 和 `dpc_sources.txt` / `dpc_sources_cla.txt`，**切勿手工修改生成文件**。

### Kconfig 顶层菜单结构

打开 `guiconfig`（图形窗口）或 `menuconfig`（终端界面）后，可以看到 7 个清晰的分类菜单：

```text
├── 平台与硬件后端       # 目标平台（Host / Zynq-7000 / F28377S / ARM Cortex-M）、核心选择、数学后端、CLA、RAMFUNC
├── L0 核心             # 双精度开关（ENABLE_F64）、次正规数冲零（SAFE_DENORMAL）、调试断言级别
├── L1 基础算法         # 10 个基础数学模块 + 13 个 DSP 滤波/变换模块 + 1 个 Q15/Q31 定点核
├── L2 控制与观测       # 12 个浮点控制器 + 1 个 Q31 PI + 4 个参考生成器 + 15 个锁相环/观测器/辨识模块
├── L2 电力电子基础     # 13 个浮点调制器 + 1 个 Q15 SVPWM + 7 个测量模块 + 5 个软件保护模块
├── L3 控制应用         # 6 个公共框架 + 16 个电源/新能源应用(4 子类) + 8 个电机/伺服应用(5 子类)
└── 主机验证            # 单元测试、闭环 SIL 与性能基准（仅选择 Host 平台时可见）
```

### 交互式裁剪步骤

```sh
# 第 1 步：以最接近目标的预设初始化一个独立构建目录
cmake -S . -B build/my_proj -DDPC_DEFCONFIG=zynq7000_cpu0_all_defconfig

# 第 2 步：打开图形化菜单勾选需要的模块（Windows 推荐 guiconfig）
cmake --build build/my_proj --target guiconfig
# 或终端版：cmake --build build/my_proj --target menuconfig

# 第 3 步：把裁剪好的精简配置安全导出保存（不会覆盖仓库自带预设）
cmake --build build/my_proj --target exportdefconfig
# 输出文件位于：build/my_proj/exported_defconfig
```

> **提示**：请将 `build/my_proj/exported_defconfig` 复制到您的工程目录中作为长期版本控制的配置种子（例如 `my_board_defconfig`），后续用 `-DDPC_CONFIG_FILE=my_board_defconfig` 即可 100% 复现构建。

### 常用配置项速查表

| Kconfig 符号 | 含义与建议 |
|---|---|
| `PLATFORM_HOST` / `PLATFORM_ZYNQ7000` / `PLATFORM_F2837XS` / `PLATFORM_CORTEX_M` | 四选一目标平台，自动决定数学后端与编译器校验规则 |
| `CORE_CPU0` / `CORE_CPU1` | Zynq-7000 双核选择 |
| `CORTEX_M_M4F` / `CORTEX_M_M7F_DP` / `CORTEX_M_M7F_SP` | ARM Cortex-M 内核选择：STM32G4/F4 选 M4F，STM32H7 选 M7F DP（硬件双精度） |
| `BACKEND_TRIG_LIBM` / `POLY` / `TMU` | 三角函数后端：Host 默认 `LIBM`，Zynq / Cortex-M 默认 `POLY`（无分支高速内联），F28377S 默认 `TMU`（硬件指令） |
| `ENABLE_F64` | 开启 L1/L2 双精度 `_f64` 接口；Zynq 与 STM32H7 (M7F DP) 默认开启，F28377S 与 STM32G4/F4 (M4F) 默认关闭 |
| `SAFE_DENORMAL` | 默认开启：冲零极小次正规数，避免部分处理器发生次正规数性能断崖 |
| `ENABLE_CLA` + `CLA_MOD_PI` / `CLA_MOD_FOC_CURRENT` | TI F28377S 专用：为 CLA 协处理器生成独立的 `.cla` 源文件清单与库 |
| `SECT_RAMFUNC_ENABLE` | 将快环热点函数放入快速内存段（F28377S 默认 `.TI.ramfunc`，Cortex-M 默认 `.RamFunc`，Zynq 默认 `.dpc_fast_text`） |
| `DEBUG_ASSERT_LEVEL` | `0` 关闭断言（发布）；`1` 启用 `DPC_ASSERT` 回调便于开发期抓空指针或非法参数 |

---

## 3.3 集成方式 A：一键导出源码至 TI CCS / Xilinx Vitis（推荐嵌入式工程）

如果您的嵌入式工程由 **TI Code Composer Studio (CCS)** 或 **Xilinx Vitis / SDK** 管理，不需要引入 CMake，直接使用 `tools/export/dpc_export.py` 导出一个完全自包含的干净源码包即可：

```sh
# 示例 1：导出 Zynq-7000 Vitis 源码包
python tools/export/dpc_export.py -c configs/zynq7000_cpu0_all_defconfig -o build/export-zynq

# 示例 2：导出 TI F28377S CCS 源码包（含 CLA 清单）
python tools/export/dpc_export.py -c configs/f2837xs_all_defconfig -o build/export-f2837xs

# 示例 3：使用您自己用 exportdefconfig 裁剪出来的配置
python tools/export/dpc_export.py -c my_board_defconfig -o build/export-my-board
```

### 导出目录内容

```text
build/export-xxx/
├── include/                    # 全部公共头文件（含已生成的 include/L0/core/dpc_autoconf.h）
├── src/                        # 仅包含本次勾选模块对应的 C99 源文件（多余模块零拷贝）
├── port/                       # 仅包含目标平台对应的移植文件
├── dpc_sources.txt             # 需要加入 CPU 编译的源文件相对路径清单
├── dpc_sources_cla.txt         # 需要加入 CLA 编译的源文件清单（仅 F28377S 启用 CLA 时非空）
├── .config                     # 本次导出的完整配置快照（便于追溯）
└── LICENSE / NOTICE            # Apache-2.0 许可文件
```

### 在 Vitis / CCS 中接入的 3 个步骤

1. **添加头文件搜索路径**：将导出目录下的 `include/` 加入编译器的 Include Path（无需再单独添加 `generated/`，导出脚本已自动把 `dpc_autoconf.h` 放入 `include/L0/core/`）。
2. **添加源文件**：按 `dpc_sources.txt` 将 `src/` 和 `port/` 下的 `.c` 文件加入工程（或直接将整个 `src/` 和 `port/` 加入，因为导出目录里只包含已选中的源文件）。
3. **编译选项要求**：
   - **Xilinx Vitis（Zynq-7000）**：开启 C99（`-std=c99`）与硬浮点（`-mcpu=cortex-a9 -mfpu=vfpv3 -mfloat-abi=hard`）。详细步骤见「三、目标平台移植与实板验证 → Xilinx Zynq-7000 移植与集成」。
   - **TI CCS（F28377S）**：使用 EABI、开启 `--float_support=fpu32 --tmu_support=tmu0`；若启用 CLA，将 `dpc_sources_cla.txt` 列出的 `.cla` 文件加入 CLA1 编译配置，并在 `.cmd` 链接脚本中分配 `.TI.ramfunc`。详细步骤见「三、目标平台移植与实板验证 → TI TMS320F28377S 移植与集成」。

> **小技巧**：官方 Release 已预打包 `dpck-v2.0.0-export-zynq7000.zip`、`dpck-v2.0.0-export-f2837xs.zip`、`dpck-v2.0.0-export-cortex-m4f.zip` 和 `dpck-v2.0.0-export-cortex-m7f.zip`，可直接解压试用。

---

## 3.4 集成方式 B：CMake 构建与 `find_package(dpck)`

### 1. 主机构建并运行单元测试

```sh
cmake -S . -B build/host -DCMAKE_BUILD_TYPE=Release -DDPC_DEFCONFIG=host_all_defconfig
cmake --build build/host --config Release
ctest --test-dir build/host -C Release --output-on-failure --no-tests=error
```

Windows 下使用 MinGW GCC 时追加 `-G "MinGW Makefiles"`；使用 Visual Studio 时直接运行即可。

### 2. 安装并在外部 CMake 工程中引用

```sh
# 安装库与头文件到指定目录
cmake --install build/host --prefix build/install_dpck
```

在您自己工程的 `CMakeLists.txt` 中引入：

```cmake
find_package(dpck CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE dpck::dpck)
```

### 3. 命令行交叉编译 Zynq-7000、ARM Cortex-M 与 F28377S

```sh
# Zynq-7000 CPU0（支持自动通过 QEMU 运行验证）
cmake -S . -B build/zynq-cpu0 -DCMAKE_BUILD_TYPE=Release \
  -DDPC_DEFCONFIG=zynq7000_cpu0_all_defconfig \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/arm-cortex-a9-none-eabi.cmake
cmake --build build/zynq-cpu0
ctest --test-dir build/zynq-cpu0 -V --no-tests=error

# ARM Cortex-M4F (STM32G4 / F4) 与 Cortex-M7F (STM32H7)
cmake -S . -B build/stm32g4 -DCMAKE_BUILD_TYPE=Release \
  -DDPC_DEFCONFIG=cortex_m4f_all_defconfig \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/arm-cortex-m4f-none-eabi.cmake
cmake --build build/stm32g4

cmake -S . -B build/stm32h7 -DCMAKE_BUILD_TYPE=Release \
  -DDPC_DEFCONFIG=cortex_m7f_all_defconfig \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/arm-cortex-m7f-none-eabi.cmake
cmake --build build/stm32h7

# TI F28377S（配置 TI_CGT_ROOT 环境变量或缓存变量）
cmake -S . -B build/f2837xs -DDPC_DEFCONFIG=f2837xs_all_defconfig -DTI_CGT_ROOT="C:/ti/ti-cgt-c2000"
cmake --build build/f2837xs
```

---

## 3.5 代码中如何 `#include` 头文件

支持以下两种包含方式，推荐方式二（显式按需包含，编译更快、依赖更清晰）：

```c
/* 方式一：总聚合头，自动包含当前 Kconfig 启用的全部模块 */
#include "dpck.h"

/* 方式二：按模块精确包含（推荐） */
#include "L2/ctrl/controller/dpc_pi_f32.h"
#include "L3/app/power/dcdc/dpc_buck_f32.h"
#include "L3/app/common/dpc_param_shadow.h"
```

若开启了 `ENABLE_F64=y` 需要双精度版本，把头文件及函数后缀的 `_f32` 改为 `_f64` 即可（例如 `#include "L2/ctrl/controller/dpc_pi_f64.h"` 与 `dpc_pi_run_f64()`）。
