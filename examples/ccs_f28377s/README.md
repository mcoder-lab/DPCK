# TI Code Composer Studio 12.8.0 原生示例工程（TMS320F28377S C28x + CLA1）

本示例采用 TI 官方标准 `.projectspec` 工程格式（`dpck_f28377s_demo.projectspec`），**零 C2000Ware / SysConfig 外部路径依赖**，在任意一台安装有 **Code Composer Studio 12.8.0** 的电脑上均可直接导入、编译、链接并产出带 CLA1 任务的 `dpck_f28377s_demo.out`。

示例包含：
- **C28x CPU1 侧**（`src/main.c`）：48V → 12V 同步 Buck（`dpc_buck_f32`）+ 状态机（`dpc_fsm`）+ 分频（`dpc_ratediv`）+ 无锁参数影子（`dpc_param_shadow`）+ 3 通道触发录波（`dpc_scope_f32`）+ `dpc_dbg_proto.h` 帧导出；
- **CLA1 协处理器侧**（`src/dpck_cla_tasks.cla` + `src/dpck_cla_shared.h`）：`Cla1Task1` 实时调用 `dpc_cla_pi_run_f32` 与 `dpc_cla_foc_current_run_f32`；
- **独立链接脚本与目标配置**：`cmd/dpck_f28377s_ram.cmd`（含 `.TI.ramfunc`、`Cla1Prog`、`CpuToCla1MsgRAM`、`Cla1ToCpuMsgRAM`）与 `targetConfigs/TMS320F28377S.ccxml`。

## 在 Code Composer Studio 12.8.0 中打开并编译

1. 打开 **Code Composer Studio 12.8.0**，选择任意工作空间；
2. 点击顶部菜单 `Project → Import CCS Projects...`；
3. 点击 `Browse...`，选择本仓库的 `examples/ccs_f28377s` 目录（或下方导出的独立目录 `build/ready_examples/ccs_f28377s_demo`）；本工程采用 **100% 自包含 `action="copy"`**（无 `DPCK_ROOT` 外部路径变量、无外链文件、无 C2000Ware 依赖），导入任意磁盘的工作空间后全部头文件、源文件与 `.cmd` 均完整复制进工程目录，零缺文件；
4. 在列表中勾选 **`dpck_f28377s_demo`**，点击 **Finish**；
5. 右键工程选择 **Build Project**（默认提供 `CPU1_RAM_Debug` 与 `CPU1_RAM_Release` 两套配置，均已开启 `--abi=eabi --c99 --float_support=fpu32 --tmu_support=tmu0 --vcu_support=vcu2 --cla_support=cla1`，并在 `main()` 开头内置纯 C 硬件看门狗关闭，可直接 JTAG 下载至实板 RAM 运行）。

> 如需把示例工程整体拷到没有 DPCK 仓库的另一台电脑，直接运行：
> ```sh
> python -B examples/ccs_f28377s/sync_ccs_project.py --export-standalone build/ready_examples/ccs_f28377s_demo
> ```
> 即可产出完全独立的 `build/ready_examples/ccs_f28377s_demo/` 文件夹，直接用 CCS 12.8.0 导入该目录即可一键编译。

## 调试与波形导出

1. 在 CCS Debug 视图运行至稳定后，可在 **Expressions** 窗口观察：
   - `g_dpck_version`（`0x00010400` 表示 `v1.4.0`）
   - `g_dpck_demo_done`（完成标志 `0xC0DE1100`）
   - `g_dpck_final_vout` / `g_dpck_final_il` / `g_dpck_demo_faults`
2. 在 **Memory Browser** 中定位 `g_dpck_scope_frame`，点击 **Save Memory** 保存 `g_dpck_scope_frame_words * 2` 个 16 位字为原始二进制 `ccs_scope.dpck`，再用 PC 上位机一键绘波形：

```sh
PYTHONPATH=tools python -m dpck_tools.debug scope ccs_scope.dpck --ch-names Vout,IL,Duty --out-html ccs_scope.html
```

> **安全边界**：本示例默认运行软件合成 Buck 模型，不驱动真实 ePWM 或高压功率级。接入真实板卡时请结合 C2000Ware DriverLib 在 `[BSP HOOK]` 处接入 ADC/ePWM/TripZone 硬件保护。
