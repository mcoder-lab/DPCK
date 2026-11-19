# DPCK M0

DPCK 是跨平台的数字电源及电机控制 C 算法库。M0 用单精度 PI 验证从配置、参考实现、构建到目标处理器的交付链路。

| 目录 | 职责 |
|---|---|
| `include/L0/core`、`src/L0/core`、`port` | 类型与 ABI、配置、编译器抽象、屏障、数学后端、版本 |
| `include/L1/math`、`src/L1/math` | 基础运算。M0 的限幅为头文件内联实现 |
| `include/L2/ctrl/controller`、`src/L2/ctrl/controller` | PI 配置、状态和控制律 |
| `include/L3/app`、`src/L3/app` | M1 的 FOC 与 Buck 应用接入位置 |
| `tools`、`test`、`sim`、`benchmark` | 配置生成、参考实现、黄金向量、验证、仿真与计时 |

以 `include/` 为头文件搜索根，使用 `#include "dpck.h"` 或 `#include "L2/ctrl/controller/dpc_pi.h"`。直接编译源码时，同时加入构建目录的 `generated/`，其中的 `L0/core/dpc_autoconf.h` 由 Kconfig 生成。

## 构建与验证

需要 Python 3.10+ 和 CMake 3.20+。Windows 上使用 MinGW 时，可给配置命令加 `-G "MinGW Makefiles"`；Visual Studio 生成器从已安装的工具链中选择。

```sh
python -m pip install -r tools/requirements.txt
cmake -S . -B build/host -DCMAKE_BUILD_TYPE=Release
cmake --build build/host --config Release
ctest --test-dir build/host -C Release --output-on-failure --no-tests=error
```

主机测试包括 Unity、Python 黄金向量、参数边界、饱和与复位、长跑、f64 生成器样本和 C++ 头文件。配置 `host_sim_defconfig` 构建 `dpck_pi_sil`，运行时输出阶跃响应 CSV，CTest 校验超调和稳态误差。Release 主机配置另生成 `dpck_bench`，测量未饱和运行路径的批量耗时。

### Zynq-7000 与 QEMU

把 `arm-none-eabi-gcc` 和 `qemu-system-arm` 放入 PATH。也可传入 `DPC_ARM_GCC`、`DPC_QEMU` 指定二者的完整路径。Windows 上使用能调用 GCC 的生成器，例如 MinGW Makefiles 或 Ninja。

```sh
cmake -S . -B build/zynq-cpu0 -DCMAKE_BUILD_TYPE=Release -DDPC_DEFCONFIG=zynq7000_cpu0_baremetal_defconfig -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/arm-cortex-a9-none-eabi.cmake
cmake --build build/zynq-cpu0
ctest --test-dir build/zynq-cpu0 -V --no-tests=error
```

`dpck_zynq_qemu.elf` 由 `xilinx-zynq-a9` 启动，验证硬浮点 ABI 下的黄金向量、边界、长跑和 L0 后端。CPU1 裸机库使用 `zynq7000_cpu1_baremetal_defconfig` 构建。CPU0 的板级计时镜像是 `dpck_zynq_pil.elf`，操作见 [Zynq 移植与 PIL](docs/porting/zynq7000.md)。

### F28377S C28x 与 CLA

设定 `TI_CGT_ROOT` 为 TI C2000 CGT 25.11.1.LTS 安装目录，包含 `bin/cl2000`（Windows 为 `cl2000.exe`）。设定 `C2000WARE_ROOT` 为 C2000Ware 目录时，同时链接 RAM PIL。也可以通过同名 CMake 缓存变量指定这两个目录。

```sh
cmake -S . -B build/f2837xs -DDPC_DEFCONFIG=f2837xs_defconfig
cmake --build build/f2837xs
```

产物为 `lib/dpck.lib`、`lib/dpck_cla.lib`，以及启用 C2000Ware 时的 `dpck_f28377s.out` 和链接映射。普通库使用 C28x EABI、FPU32、TMU0 与 VCU2。CLA 独立以 CLA1 编译。上板流程见 [F28377S 移植与 PIL](docs/porting/f2837xs.md)。

## 配置与源码导出

用 `DPC_DEFCONFIG` 选择 `configs/` 中的配置，或用 `DPC_CONFIG_FILE` 指向已有配置。每种目标 ABI 使用独立构建目录。构建目标 `menuconfig`、`guiconfig` 修改当前配置，`savedefconfig` 将当前配置回写到选定的种子配置。生成头和静态库使用同一份配置，应用可比对 `DPC_CONFIG_SHA256` 和 `dpc_config_hash()`。

```sh
python tools/export/dpc_export.py -c configs/f2837xs_defconfig -o build/export-f2837xs
python tools/ci/check_tree.py
python tools/ci/check_configs.py
python tools/codegen/gen_precision.py --check
```

导出仅需配置和 Python，可将清单中的 CPU 源文件与 CLA 源文件分别加入 CCS 或 Vitis，包含搜索目录指向导出的 `include/`。CMake 库支持 `cmake --install`，主机和 Zynq 可通过 `find_package(dpck CONFIG REQUIRED)` 使用 `dpck::dpck`。

[PI 算法及误差边界](docs/algorithms/L2/ctrl/controller/pi.md) · [M0 验证记录](docs/verification/m0.md)
