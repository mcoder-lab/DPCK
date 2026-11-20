# DPCK

**L0–L2 后续开发总规划与每次变更核对清单：**
[开发路线 B0–B8](docs/development/l0_l2_roadmap.md) ·
[模块台账](docs/development/l0_l2_module_inventory.md) ·
[提交前检查单](docs/development/development_checklist.md) ·
[B0 验收记录](docs/development/b0_acceptance.md) ·
[B1 L0 验收记录](docs/development/b1_acceptance.md) ·
[L0 基础算法设计](docs/algorithms/L0/core/foundations.md) ·
[B2 数学验收记录](docs/development/b2_acceptance.md) ·
[B2 数学算法设计](docs/algorithms/L1/math/b2.md) ·
[B3 DSP 验收记录](docs/development/b3_acceptance.md) ·
[B3 DSP 算法设计](docs/algorithms/L1/dsp/b3.md) ·
[B4 控制/参考验收记录](docs/development/b4_acceptance.md) ·
[B4 控制/参考算法设计](docs/algorithms/L2/ctrl/b4.md) ·
[B5 测量/保护验收记录](docs/development/b5_acceptance.md) ·
[B5 测量/保护算法设计](docs/algorithms/L2/pe/b5.md) ·
[B6 同步/观测验收记录](docs/development/b6_acceptance.md) ·
[B6 同步/观测算法设计](docs/algorithms/L2/ctrl/observer/b6.md) ·
[B7 通用调制验收记录](docs/development/b7_acceptance.md) ·
[B7 通用调制算法设计](docs/algorithms/L2/pe/b7.md) ·
[B8 全量验收记录](docs/development/b8_acceptance.md) ·
[MISRA 偏离台账](docs/verification/misra_deviations.md) ·
[L3 公共运行框架](docs/algorithms/L3/app/common.md) ·
[离线设计与 Python 仿真绑定](docs/verification/design_and_bindings.md)。

DPCK 是跨平台数字电源及电机控制 C 算法库。M0 验证 PI 链路，M1 包括有感 PMSM FOC 和同步 Buck；M2 已实现电网同步/测量、PR/Notch/ATO、桥式 Boost PFC、霍尔与 SMO/I/f 无感 PMSM FOC，并开放 L1/L2 f64。M3 软件范围已加入 DAB SPS/EPS、LLC PFM/Burst、图腾柱 PFC、三相并网电流环、磁链观测与 Rs/Ld/Lq/ψf 自辨识/PI 整定，并通过主机及 Zynq QEMU 回归；高压实物、并网标准、最坏周期与功率板硬件验收仍未完成。

| 目录 | 职责 |
|---|---|
| `include/L0/core`、`src/L0/core`、`port` | 类型与 ABI、配置、编译器抽象、屏障、数学后端、版本 |
| `include/L1/math`、`src/L1/math` | 基础运算。M0 的限幅为头文件内联实现 |
| `include/L2/ctrl`、`include/L2/pe`、`src/L2` | PI/PR、Notch、ATO/SMO/Flux、PLL、功率/RMS/ZCD、FRA、SPS/EPS/PFM/Burst/交错调制与保护 |
| `include/L3/app`、`src/L3/app` | 编码器/霍尔/SMO PMSM FOC、Buck、桥式/无桥图腾柱 PFC、DAB SPS/EPS、LLC、三相并网、电机参数辨识/整定 |
| `tools`、`test`、`sim`、`benchmark` | 配置生成、参考实现、黄金向量、验证、仿真与计时 |

以 `include/` 为头文件搜索根，使用 `#include "dpck.h"` 或 `#include "L2/ctrl/controller/dpc_pi.h"`。直接编译源码时，同时加入构建目录的 `generated/`，其中的 `L0/core/dpc_autoconf.h` 由 Kconfig 生成。

## M1 构建与验证

需要 Python 3.10+ 和 CMake 3.20+。Windows 上使用 MinGW 时，可给配置命令加 `-G "MinGW Makefiles"`；Visual Studio 生成器从已安装的工具链中选择。

```sh
python -m pip install -r tools/requirements.txt
cmake -S . -B build/host -DCMAKE_BUILD_TYPE=Release -DDPC_DEFCONFIG=host_m1_defconfig
cmake --build build/host --config Release
ctest --test-dir build/host -C Release --output-on-failure --no-tests=error
```

主机测试包括 Unity、Python 黄金向量、参数边界、异常停机、长跑、f64 生成器样本和 C++ 头文件。M1 SIL 检查 Buck 的两种模式及编码器 FOC 的完整闭环。原 `host_test_defconfig` 和 `host_sim_defconfig` 可单独运行 M0 PI 测试或阶跃仿真。

覆盖率回归使用 GCC Debug 配置追加 `-DDPC_COVERAGE=ON -DDPC_FLOAT_TRAPS=ON`，在运行 CTest 后执行 `python tools/ci/check_coverage.py <构建目录>`。算法、采样与调度约定见 [M1 算法](docs/algorithms/m1.md)。

### Zynq-7000 与 QEMU

把 `arm-none-eabi-gcc` 和 `qemu-system-arm` 放入 PATH。也可传入 `DPC_ARM_GCC`、`DPC_QEMU` 指定二者的完整路径。Windows 上使用能调用 GCC 的生成器，例如 MinGW Makefiles 或 Ninja。

```sh
cmake -S . -B build/zynq-cpu0 -DCMAKE_BUILD_TYPE=Release -DDPC_DEFCONFIG=zynq7000_cpu0_m1_defconfig -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/arm-cortex-a9-none-eabi.cmake
cmake --build build/zynq-cpu0
ctest --test-dir build/zynq-cpu0 -V --no-tests=error
```

`dpck_zynq_qemu.elf` 由 `xilinx-zynq-a9` 启动，验证硬浮点 ABI 下的组件、数值保护、长跑和三组闭环。CPU1 裸机库使用 `zynq7000_cpu1_m1_defconfig`。CPU0 板级计时镜像为 `dpck_zynq_pil.elf`。 [Zynq 移植与 PIL](docs/porting/zynq7000.md)

### F28377S C28x 与 CLA

设定 `TI_CGT_ROOT` 为 TI C2000 CGT 25.11.1.LTS 安装目录，包含 `bin/cl2000`（Windows 为 `cl2000.exe`）。设定 `C2000WARE_ROOT` 为 C2000Ware 目录时，同时链接 RAM PIL。也可以通过同名 CMake 缓存变量指定这两个目录。

```sh
cmake -S . -B build/f2837xs -DDPC_DEFCONFIG=f2837xs_m1_defconfig
cmake --build build/f2837xs
```

产物为 `lib/dpck.lib`、`lib/dpck_cla.lib`，以及启用 C2000Ware 时的 `dpck_f28377s.out` 和链接映射。普通库使用 C28x EABI、FPU32、TMU0 与 VCU2。CLA 独立以 CLA1 编译 PI 与共享 FOC 电流环，RAM PIL 包含 CPU/CLA 比对入口。 [F28377S 移植与 PIL](docs/porting/f2837xs.md)

## M2 第一组：电网同步与测量

本阶段新增专用配置 `host_m2_grid_defconfig`，它选择 M1 以及五个 L2 电网组件；亦可单独在 `menuconfig/guiconfig` 中开启模块。接口及电网安全边界见 [M2 Grid 算法](docs/algorithms/m2_grid.md)，软件回归与未验收项见 [M2 Grid 验证](docs/verification/m2_grid.md)。

```sh
cmake -S . -B build/m2-host -DDPC_DEFCONFIG=host_m2_grid_defconfig -DCMAKE_BUILD_TYPE=Release
cmake --build build/m2-host --config Release
ctest --test-dir build/m2-host -C Release --output-on-failure --no-tests=error
PYTHONPATH=tools python -m dpck_tools.golden.m2_grid --check
```

Zynq CPU0/CPU1 采用 `zynq7000_cpu0_m2_grid_defconfig` / `zynq7000_cpu1_m2_grid_defconfig`；F28377S 采用 `f2837xs_m2_grid_defconfig`。M2_GRID **尚无**单相 PFC 的功率级闭环、PF/THD 指标和无感电机实板启动验证。

## M2 全部软件模块的构建和验收边界

`host_m2_defconfig` 打开 M2 全部 f32 算法和 L1/L2 f64；Zynq CPU0/CPU1 使用 `zynq7000_cpu0_m2_defconfig`、`zynq7000_cpu1_m2_defconfig`，双精度由 VFPv3 执行。F28377S 的 `f2837xs_m2_defconfig` **默认关闭 f64**，避免 FPU32 上的双精度软件模拟进入快环；CLA 仅构建既有安全 f32 热点子集。

```sh
cmake -S . -B build/m2-full -DDPC_DEFCONFIG=host_m2_defconfig -DCMAKE_BUILD_TYPE=Release
cmake --build build/m2-full --config Release
ctest --test-dir build/m2-full -C Release --output-on-failure --no-tests=error

# 与 Zynq 一致的多项式三角函数后端（独立构建目录）
cmake -S . -B build/m2-poly -DDPC_DEFCONFIG=host_m2_poly_defconfig
cmake --build build/m2-poly --config Release
ctest --test-dir build/m2-poly -C Release --output-on-failure --no-tests=error
```

另可单独选择 M2_GRID、M2_ALGORITHMS、M2_PFC、M2_HALL 分阶段构建。软件验证包括 PR/Notch/ATO 参考向量、单相 PFC 平均模型 PF/THD 指标、霍尔和 SMO/I/f 电机平均模型、故障注入、持续运行、f64 数值精度及跨平台 QEMU。详情见 [M2 算法与安全条件](docs/algorithms/m2.md) 和 [M2 软件验证记录](docs/verification/m2.md)。

**软件仿真通过不代表实物功率板可直接上电。** 高压整流、门极保护、预充电、失锁、母线与电流硬件保护以及电机零速可靠启动必须在符合 D4.2 安全规程的真实设备上单独验证。板上周期数、最坏抖动与整机 PF/THD 不能用这里的 SIL 数值替代。

## M3 首批软件切片：隔离式 DAB SPS 与开关控制基础

已增加单移相 DAB 的软件双向电压 PI 控制及故障互锁，并交付 FRA 单频锁相测量、PFM 变频指令、Burst 迟滞门控和 Interleave 交错相位。L2 模块同时公开 f32 / f64 CPU 接口，L3 DAB 仍为 f32。这是 M3 隔离/并网规划的**第一批软件能力**，尚不包含 EPS、LLC、图腾柱 PFC、并网逆变器或电机参数自整定。

默认开发配置 `host_m3_dab_defconfig` 在 M2 集成回归上测试新增切片；仅需 DAB 时使用 `host_m3_dab_only_defconfig`，不自动启用其它应用。各模块在 L2/L3 原菜单下单独选择，**没有编号或快速构建方案菜单**。

```sh
cmake -S . -B build/m3-dab -DDPC_DEFCONFIG=host_m3_dab_defconfig -DCMAKE_BUILD_TYPE=Release
cmake --build build/m3-dab --config Release
ctest --test-dir build/m3-dab -C Release --output-on-failure --no-tests=error

# 裁剪构建，不附带 M1/M2 应用
cmake -S . -B build/m3-dab-only -DDPC_DEFCONFIG=host_m3_dab_only_defconfig
cmake --build build/m3-dab-only --config Release
ctest --test-dir build/m3-dab-only -C Release --output-on-failure --no-tests=error
```

目标配置为 `zynq7000_cpu0_m3_dab_defconfig`、`zynq7000_cpu1_m3_dab_defconfig` 和 `f2837xs_m3_dab_defconfig`。已检查主机闭环模型（正反向移相、负载及母线变化）、46 组 DAB 参数/故障、104 万采样 FRA 稳定性、参考一阶系统的复频响及相应 C28x/CLA 编译。算法原理、单位和电力电子硬件安全边界见 [M3.1 算法说明](docs/algorithms/m3.md)，测试、覆盖率及硬件待验收项见 [M3.1 软件验证报告](docs/verification/m3.md)。

**DAB 输出只是相位和 PWM 软件许可请求，不是可直接驱动桥臂的安全门极序列。** 隔离安全、硬件快速过流保护、死区、磁芯与 ZVS 工况、真板闭环和最坏 ISR 时间均尚未验收。

## M3 软件集成：隔离式变换、并网与 PMSM 参数整定

上述 M3.1 历史切片仍然可独立构建。**M3.2 已在软件层面补齐路线图所列应用**：DAB EPS、LLC 变频软启动与 Burst、图腾柱 PFC 过零切换、三相 SRF-PLL/dq 并网电流环、磁链观测器、Rs/Ld/Lq/ψf 分阶段辨识和电流 PI 自整定。L2 EPS 与磁链观测器同时生成 f64；L3 软件核心为 f32。没有新增顶层快速方案或序号，`M3=y` 只位于兼容阶段菜单，普通项目可按算法独立裁剪。

```sh
cmake -S . -B build/m3 -DCMAKE_BUILD_TYPE=Release -DDPC_DEFCONFIG=host_m3_defconfig
cmake --build build/m3 --config Release
ctest --test-dir build/m3 -C Release --output-on-failure --no-tests=error
```

完整 M3 主机 GCC/MSVC 软件回归 **14/14**、Zynq CPU0 QEMU **1/1**；Zynq CPU1 静态库与 F28377S C28x/CLA1 RAM PIL 编译/链接通过。L0–L2 行/分支覆盖率 98.16%/90.16%，L3 行/分支覆盖率 94.70%/74.37%。详细算法约束见 [M3 软件算法说明](docs/algorithms/m3_full.md)，运行记录及硬件待验收项见 [M3 软件验证报告](docs/verification/m3_full.md)。

**这些结果不能替代独立硬件保护、功率板验证及并网安全认证。** EPS ZVS/磁通、LLC 容性区/ZVS、图腾柱门极同步、主动防孤岛和实际自动注入/机械安全均需要单独设计与测试。

## 代码格式与注释对齐

DPCK 使用两阶段格式化：先由 `.clang-format` 统一缩进、括号和多行注释，再将**同一文件内所有结构体成员的 `/**<` 注释对齐到同一列**。原生 `clang-format -i` 只能在连续声明组内对齐，不能单独代替本项目的格式工具。对齐以该文件最长的成员声明为准；任何源文件不得超过 120 显示列（中文按双列计算）。

```sh
# 安装 clang-format 并放入 PATH 后，统一整理手写 C/C++/CLA 代码，随后再生成 f64 镜像
python tools/ci/check_code_style.py --fix
# 提交前检查（只使用 Python，不依赖 clang-format 安装）
python tools/ci/check_code_style.py --check
python -m unittest discover -s tools/ci -p 'test_code_style.py'
python tools/codegen/gen_precision.py --check
```

Windows 上若 `clang-format` 没有加入 PATH，可给 `--fix` 增加 `--clang-format "<clang-format.exe 路径>"`；本地还可使用 `--verify-formatter --clang-format "<路径>"` 检查完整两阶段格式化的幂等性。不要直接编辑自动生成的 f64 或黄金向量文件。

## 配置与源码导出

`DPC_DEFCONFIG` 选择 `configs/` 内的预设，`DPC_CONFIG_FILE` 可指向任意已有配置；不同目标平台/CPU 应使用**不同构建目录**。运行时配置会生成 `DPC_CFG_*` 头文件、CPU/CLA 源码清单及 `DPC_CONFIG_SHA256`，不要直接修改自动生成文件。

### 菜单分类与应用选择

`menuconfig` 与 `guiconfig` 的顶层菜单按用途组织：

```text
平台与硬件后端（目标芯片/CPU、数学后端、CLA/快速内存）
L0 核心：数值精度与调试
L1 基础算法（基础数学、DSP 滤波与坐标变换）
L2 控制与观测（PI/PR/Notch、PLL、ATO/SMO、Ramp）
L2 电力电子基础（SVPWM、校准/功率测量、故障保护）
L3 控制应用（PMSM 传感器/FOC、Buck/PFC）
主机测试、仿真与性能基准（只在主机平台可见）
```

顶层不再显示“快速构建方案”，使用时直接到「L3 控制应用」选择 Buck、Boost PFC 或编码器/霍尔/SMO FOC，依赖的基础算法会自动启用，不会额外选择其他应用。旧的 M1/M2 累计阶段开关仅放在「L3 控制应用 → 旧配置兼容」折叠菜单中，用于保持已有 `configs/*_defconfig` 和测试矩阵的兼容性；新工程无需选择它们。完整 M2 仍可直接使用 `host_m2_defconfig`，原有 `DPC_CFG_*` 名称不变。

### 打开、保存、导出配置

先配置项目，再在同一个构建目录打开界面（Windows `menuconfig` 要在交互式终端运行，`guiconfig` 需要 Tkinter）：

```sh
cmake -S . -B build/host -DDPC_DEFCONFIG=host_m2_defconfig
cmake --build build/host --target guiconfig
# 或：cmake --build build/host --target menuconfig
```

界面里的保存只修改 `build/host/.config`，生成的头文件和静态库下次构建会依该配置更新。**推荐先安全导出，不会修改仓库中的预设：**

```sh
cmake --build build/host --target exportdefconfig
# 输出：build/host/exported_defconfig
# 核对后可以自行复制为 configs/my_project_defconfig
```

`savedefconfig` 是**明确回写**命令，会覆盖当前 `DPC_DEFCONFIG` 对应的仓库文件，或 `DPC_CONFIG_FILE` 指定的外部种子；请先确认这是你的意图。最小配置使用稳定排序，避免仅因菜单改位置产生大批 Git 差异。不要在无交互终端或 CI 管道启动 curses/Tk 菜单。

```sh
python tools/export/dpc_export.py -c configs/f2837xs_m1_defconfig -o build/export-f2837xs-m1
python tools/ci/check_tree.py
python tools/ci/check_configs.py
python -m unittest discover -s tools/ci -p "test_kconfig*.py"
python tools/codegen/gen_precision.py --check
```

导出仅需配置和 Python，可将清单中的 CPU/CLA 源文件分别加入 CCS 或 Vitis，包含搜索目录指向导出的 `include/`。CMake 库支持 `cmake --install`，主机和 Zynq 可通过 `find_package(dpck CONFIG REQUIRED)` 使用 `dpck::dpck`。

[PI 算法及误差边界](docs/algorithms/L2/ctrl/controller/pi.md) · [M0 验证记录](docs/verification/m0.md) · [M1 验证记录](docs/verification/m1.md) · [Kconfig 配置说明](DPCK_Kconfig.md)
