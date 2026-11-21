# 5. 端到端示例工程与在线调试工具

从 `v1.1.0` 起，DPCK 提供 **4 套开箱即用的完整示例工程**（覆盖 **Xilinx Vitis 2021.1**、**TI Code Composer Studio 12.8.0** 和 **PC CMake 主机仿真**）以及配套的 **轻量调试帧协议 + Python 示波/扫频/调参上位机工具**（`dpck_tools.debug`）。

---

## 5.1 四大示例工程一览（`examples/`）

| 示例目录 | 目标 IDE / 平台 | 演示内容 |
|---|---|---|
| `examples/vitis_zynq7020/` | **Xilinx Vitis 2021.1**（`fpga/test_002.xsa`，`XC7Z020`） | 一键生成原生 Vitis 2021.1 平台与工作空间；20 kHz `XScuTimer` 中断 + Buck 闭环 + FSM/RateDiv/ParamShadow/Scope + XSCT 录波导出 |
| `examples/ccs_f28377s/` | **TI CCS 12.8.0**（`TMS320F28377S` C28x + CLA1） | 零外部 SDK 依赖的官方 `.projectspec` 工程；C28x Buck + L3 框架 + `Cla1Task1`（CLA PI & FOC 电流环）+ Memory Browser 录波导出 |
| `examples/host_buck_sim/` | **Host CMake**（`find_package(dpck)`） | 48V→12V 同步 Buck 闭环、3 通道触发录波、8 频点同步 FRA 开环扫频与 Type II 自动综合闭环 |
| `examples/host_foc_dual_loop/` | **Host CMake**（`find_package(dpck)`） | 编码器 PMSM FOC 20 kHz / 2 kHz 双环 + FSM 状态机 + `dpc_param_shadow` 在线无锁提速 + 录波导出 |

---

## 5.2 在 Xilinx Vitis 2021.1 中打开 Zynq-7020 示例

本示例直接基于仓库根目录的 `fpga/test_002.xsa`（Vivado 2021.1，`XC7Z020CLG400-2`）：

```powershell
# 第 1 步：一键导出 DPCK 源码并通过 Vitis 2021.1 xsct 创建并编译完整工作空间
python -B examples/vitis_zynq7020/build_vitis_project.py
# 若 Vitis 不在默认 D:\Xilinx\Vitis\2021.1，可追加 --xsct "<你的xsct.bat路径>"
```

执行完成后，将自动生成：
- 原生 Vitis 2021.1 工作空间：`build/vitis_zynq7020_ws/`（包含 `dpck_zynq7020_plat` 硬件平台与 `dpck_zynq7020_demo` 应用工程）
- 已编译好的可执行镜像：`build/vitis_zynq7020_ws/dpck_zynq7020_demo/Debug/dpck_zynq7020_demo.elf`

**在 Vitis 2021.1 中打开**：启动 Vitis 2021.1 → `File → Switch Workspace → Other...` → 选择 `build/vitis_zynq7020_ws`，即可直接修改源码、Build 或 JTAG 下载到 Zynq-7020 开发板运行。

---

## 5.3 在 TI Code Composer Studio 12.8.0 中打开 F28377S 示例

`examples/ccs_f28377s/` 提供 TI 官方标准 `.projectspec`（`dpck_f28377s_demo.projectspec`），**不依赖本地 C2000Ware 或 SysConfig 路径**，自动适配 CCS 12.8.0 内置的 C2000 编译器：

1. 启动 **Code Composer Studio 12.8.0**；
2. 点击顶部菜单 `Project → Import CCS Projects...`；
3. 在 `Select search-directory` 中浏览选择本仓库的 `examples/ccs_f28377s` 目录；
4. 勾选 **`dpck_f28377s_demo`** 点击 **Finish**；
5. 右键工程执行 **Build Project**（默认已配置 EABI、C99、FPU32、TMU0、VCU2、CLA1 与 `cmd/dpck_f28377s_ram.cmd` 链接脚本）。

> 如您修改了 `examples/ccs_f28377s/config/f28377s_demo_defconfig`，运行 `python -B examples/ccs_f28377s/sync_ccs_project.py` 即可同步刷新头文件和 `.projectspec` 源文件列表。

---

## 5.4 轻量调试帧协议与 Python 上位机工具（`dpck_tools.debug`）

头文件 `examples/common/dpc_dbg_proto.h` 定义了面向 **Host / ARM Cortex-A9 / TI C28x（16 位字寻址兼容）** 的统一 32 位字封装调试协议（魔数 `0x4450434B` + CRC-16/CCITT 校验），配合零依赖 Python 上位机 `python -m dpck_tools.debug` 实现三大调试能力：

### 1. 示波录波解析与离线 HTML 波形图（对接 `dpc_scope_f32`）

```sh
# 从 Host 示例、Vitis XSCT mrd 导出或 CCS Save Memory 得到的 .dpck 文件生成交互式波形图与 CSV
PYTHONPATH=tools python -m dpck_tools.debug scope buck_scope.dpck \
  --ch-names Vout,IL,Duty --out-html buck_scope.html --out-csv buck_scope.csv
```

自动输出每通道 Min / Max / Mean / Final / Vpp / 触发点数值，并生成零依赖单文件 SVG/HTML 波形报告（含橙色触发时刻标线）。

### 2. FRA 扫频 Bode 分析 + 一键补偿器综合（对接 `dpc_fra_f32` + `dpck_tools.design`）

```sh
# 解析 FRA 扫频帧（或 CSV），自动插值穿越频率/相位裕度/增益裕度，绘 Bode 图并给出 Type II C99 结构体代码
PYTHONPATH=tools python -m dpck_tools.debug fra buck_fra.dpck \
  --out-html buck_bode.html --design-type type2 --fs 100000 --fc 2000 --pm 55
```

### 3. 无锁参数影子帧编码与串口下发（对接 `dpc_param_shadow`）

```sh
# 将浮点参数打包为 CRC 保护的 PARAM 帧，并输出可直接粘贴进 C 源码的 uint32_t 数组
PYTHONPATH=tools python -m dpck_tools.debug param encode --id 1 --f32 0.8 120.0 12.5 --out param.dpck --emit-c

# 安装 pyserial 后可直接追加 --serial COM3 --baud 115200 串口下发
```

---

## 5.5 一键验证全部示例工程

```sh
# 自动安装 DPCK、构建并运行 Host Buck/FOC 示例、校验 Scope/FRA/Bode 上位机链路与 CCS projectspec
python -B tools/ci/check_examples.py --generator "MinGW Makefiles"
```

传入 `--cgt "<TI_CGT_ROOT>"` 与 `--xsct "<Vitis_xsct>"` 时，还可同步执行 F28377S `cl2000` 与 Vitis 2021.1 `xsct` 自动化编译验证。
