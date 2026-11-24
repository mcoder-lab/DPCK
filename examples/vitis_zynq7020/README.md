# Xilinx Vitis 原生示例工程（Zynq-7000 / Cortex-A9）

本示例支持基于您自己的 Vivado 导出硬件文件（`.xsa`），通过 Vitis 官方 `xsct` 自动生成完整可打开的 Vitis 工作空间（含硬件平台 `dpck_zynq7020_plat`、Standalone BSP 及默认 UTF-8 编码的应用工程 `dpck_zynq7020_demo`），演示：

- `XScuTimer` + `XScuGic` 20 kHz 真实 PS 定时中断（极简整数 ISR）；
- 同步 Buck（`dpc_buck_f32`）+ 状态机（`dpc_fsm`）+ 20 分频（`dpc_ratediv`）+ 无锁在线调参（`dpc_param_shadow`）+ 3 通道触发录波（`dpc_scope_f32`）；
- 通过 `dpc_dbg_proto.h` 将录波帧刷入 DDR，串口直接打印 XSCT JTAG 导出命令，供 `python -m dpck_tools.debug scope` 生成离线 HTML 波形图。

## 方式一：使用 DPCK Studio 图形化一键导出（推荐）

双击仓库根目录的 **`DPCK_Studio.bat`** → 选择 **Xilinx Zynq-7000 (Vitis)** → 选择您的 `.xsa` 文件 → 点击 **一键导出工程**，导出后可直接点按钮或双击 `open_in_vitis.bat` 打开 Vitis。

## 方式二：命令行生成并在 Vitis 中打开

```powershell
# 传入您自己的 .xsa 路径（自动探测本机 xsct.bat，也可追加 --xsct 指定）
python -B examples/vitis_zynq7020/build_vitis_project.py --xsa path/to/your_board.xsa
```

执行完成后会输出：
- Vitis 工作空间：`build/vitis_zynq7020_ws/`
- 编译通过的镜像：`build/vitis_zynq7020_ws/dpck_zynq7020_demo/Debug/dpck_zynq7020_demo.elf`

**在 Vitis IDE 中打开**：
1. 启动 **Xilinx Vitis**；
2. 点击 `File → Switch Workspace → Other...`，选择外层工作空间目录 `build/vitis_zynq7020_ws`；
3. 即可直接浏览、编辑、Build 或右键 `Debug As → Launch Hardware (Single Application Debug)` 下载到 Zynq-7000 开发板运行。

## 上板后导出波形到 PC 绘图

串口终端运行结束后会打印类似：

```text
XSCT dump cmd: mrd -bin -file zynq_scope.dpck 0x00112340 776
```

在 XSCT 中执行该命令导出 `zynq_scope.dpck`，再运行：

```sh
PYTHONPATH=tools python -m dpck_tools.debug scope zynq_scope.dpck --ch-names Vout,IL,Duty --out-html zynq_scope.html
```

用浏览器打开 `zynq_scope.html` 即可查看实板波形。

> **安全边界**：本示例默认运行软件合成 Buck 对象，不驱动 PL PWM 或高压功率级。接入真实 XADC / PL PWM 时请替换 `src/main.c` 中标注 `[BSP HOOK]` 的函数，并独立完成硬件保护验证。
