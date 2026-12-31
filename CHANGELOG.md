# 更新日志（CHANGELOG）

本文件遵循 [Keep a Changelog](https://keepachangelog.com/zh-CN/1.1.0/) 风格，版本号遵循语义化版本（Semantic Versioning，编码于 `include/L0/core/dpc_version.h` 与 `CMakeLists.txt`）。

---

## [未发布]

## [2.1.0] - 2026-12-31

### 新增（Added）

- **L1 抗开关毛刺无漂移均值滤波（`MOD_GLITCH_MAVG`）**：新增 `dpc_glitch_mavg_f32`（及自动镜像 `dpc_glitch_mavg_f64`），级联三点中值剔除单拍功率换流毛刺与定长展开无累积漂移均值滤波，零动态内存分配且同时兼容 CPU 与 CLA1 内联快环。
- **L3 多相交错可编程 CV/CC 同步 Buck 直流源（`APP_BUCK_CVCC` 与 `CLA_MOD_BUCK_CVCC`）**：支持 1–4 相交错并联，内置恒压/恒流双外环主模式优先迟滞仲裁、未选中环路反向跟踪抗饱和（CV↔CC 切换零超调）、三次 S 曲线无除法软启动以及实测输出电压预偏置防倒灌播种，并提供独立 CLA1 编译单元。
- **L3 跨平台零停机诊断与故障黑匣子邮箱（`MOD_DIAG_MAILBOX`）**：采用全 32 位定宽成员（兼容 C28x 16 位字寻址与 ARM/Host 32 位寻址）、双序号无锁提交、内存屏障与 32 位 FNV-1a 校验和，支持 XDS ERTM / SWD / RTT 无侵入后台直读、快环 WCET 统计、首次故障现场锁存以及驱动 `MOD_SCOPE` 自动冻结故障前预触发波形。
- **F28377S 三相交错可编程 CV/CC 同步 Buck 真机实战工程（`examples/board_f28377s_buck_cvcc/`）**：示例内自包含模块化 F2837xS 硅片级外设驱动（`bsp/` 与 `cmd/`：200 MHz 双次锁相时钟、0°/120°/240° 精确锁相零毛刺 ePWM、OTP 修调装载混合 16/12-bit ADC、CMPSS 数字多数表决异步 OST 硬封波、CPU↔CLA1 双序号无锁通信），支持裸核心板安全禁波 50 kHz CLA1 时序自检、功率板闭环运行与主机 RL+C 闭环自检三模式，并接入 `DPCK Studio` 一键导出与 `cl2000` 隔离编译链接验证。
- **DPCK Studio 开箱即用启动器与 Windows 离线绿色版（`DPCK_Studio.bat` / `dpck-v2.1.0-studio-win64.zip`）**：`DPCK_Studio.bat` 升级为四级智能自举（自动过滤 Windows Store 假别名、无 Python 时免管理员权限通过 `uv` 在 `.dpck_env/` 内拉取独立 Python 3.11 并自动安装 `kconfiglib` + `numpy`，内置官方源/清华/阿里云镜像兜底）；新增 `tools/release/build_studio_win.py` 与 Release CI 打包流水线，发版自动产出解压即用的 Windows 离线绿色版 `DPCK_Studio.exe`（支持冻结态 `ROOT` 解析与 `--run-kconfig` 内置 `guiconfig` 调度）。

## [2.0.0] - 2026-12-30

### Highlights

Run the C99 controllers on a PC, then select the modules you need for TI C2000, STM32 or Zynq-7000. DPCK Studio and the command line now share four virtual power labs. Start with the **source ZIP** for Studio, simulations and examples. The four platform ZIPs contain configured C sources, headers and build lists for firmware integration.

- **Buck** compares controllers under input sag, load changes, ADC noise, PWM delay and component tolerances. The default example finds four feasible designs out of 96. Changing the peak weight from 1 to 8 reduces the worst simulated deviation from 14.72% to 9.79% and lowers the minimum phase margin from 67.57° to 31.85°.
- **Boost, bidirectional Buck/Boost and half-bridge LLC** tune a PI loop and export accepted settings. These host models do not measure hardware timing, validate protection circuits or establish soft switching.
- **Metering and DSP** add separate forward and reverse energy totals, compensated updates and AC RMS. Numerical checks cover both single and double precision.
- **Upgrading from 1.x** requires a clean rebuild. Replace M1/M2/M3 presets, regenerate configuration and check the new Hall mapping fields, fault bits and PWM enable states.

[Quick start](https://github.com/mcoder-lab/DPCK/blob/v2.0.0/README.md#quick-start) · [中文入门](https://github.com/mcoder-lab/DPCK/blob/v2.0.0/README.zh-CN.md#快速开始) · [Power lab](https://mcoder-lab.github.io/DPCK/verification/power_lab/) · [Numerical tests](https://mcoder-lab.github.io/DPCK/verification/numerics/)

### 下载与升级

- 在 PC 上使用 Studio、运行示例或复现实验，请解压 `dpck-v2.0.0-src.zip`，按 README 安装依赖。在固件工程中集成算法时，可以直接选用下表的源码包。

| 平台包后缀 | 配置 |
|---|---|
| `f2837xs` | C28x 单精度、CLA1 PI 与 FOC 电流环，CPU 和 CLA 源文件分别列出 |
| `cortex-m4f` | Cortex-M4F 单精度，适用于 STM32G4/F4 |
| `cortex-m7f` | Cortex-M7F 双精度 FPU，启用双精度模块，适用于相应的 STM32H7 |
| `zynq7000` | Cortex-A9 CPU0，启用双精度模块 |

从 1.x 升级时，重新生成配置并全量编译应用和库。霍尔和 BLDC 配置新增 `hall_map[8]`，用全零保留默认映射。映射元素采用 `uint_least8_t`，支持 C28x 的 16 位字节。请同时复核下列故障位和 PWM 许可条件。

### 虚拟电源实验室与数值验证

- Buck 虚拟实验室支持 2P2Z 和 3P3Z 候选筛选、参考阶跃、负载突变、输入跌落、ADC 量化和噪声、PWM 延迟及器件容差扫描。可导出波形、逐工况结果和合格方案的 C 配置。
- Studio 的示例和依赖表适配高 DPI 显示，更新了中英文入门说明、实机界面截图与可复现的 Buck 对比图。
- 增加 Buck 环路扫频与多交越点检查，改进滑动平均在强抵消时的精度，以及高通滤波器对大直流偏置上小纹波的响应。
- 虚拟电源实验室新增 Buck 多目标整定、频域裕度和非理想功率级模型，在 Studio 与命令行中提供多工况波特图数据及合格方案对比。
- 新增同步 Boost、双向 Buck/Boost 和半桥 LLC 三个闭环实验，支持 PI 整定、器件容差扫描、波形复核和 C 配置导出。
- 双向电能分计增加可选的乘积补偿接口，适用于正反向电量接近的场景，复用现有状态和读取接口。
- 主机数值报告新增双向分计的有理数参考，分项报告周期量化、单拍乘法、累加和净电量读取误差。
- `MOD_RMS` 新增单、双精度交流 RMS 接口。以首样本为基准计算块均值偏移，保留大直流偏置下的微小纹波。
- `MOD_RMS` 新增滑窗峰值因数读取接口，覆盖单、双精度，复用已有平方值环形缓冲，保留原有快环和状态布局。
- `MOD_ENERGY` 新增单、双精度正反向分计接口。两侧独立补偿和限幅，支持补偿净电量读取，保留原有有符号积分接口和状态布局。
- 修复滑窗 RMS 在强脉冲移出后低估弱信号的问题。更新仍为常数时间，慢环读取改为汇总当前窗口的 1 至 64 个平方值并除以窗长。状态布局不变。
- 非等距一维插值新增可选的区间缓存接口。连续采样命中同一段时省去二分查找，原有表结构和查询接口不变。
- 增加跨段插值解析误差与缓存一致性检查，基准程序可对比连续扫描和跳段查询。
- 新增可选的补偿在线统计接口，改善大直流偏置下的微小纹波方差估计。原统计接口和状态布局保持不变。
- 修复正反向功率抵消时电能余量丢失的问题，累计值越界不足一个浮点间距时也会置位饱和标志。
- 数值报告新增十进制间距插值、中点单调性、微小纹波和双向电能检查。
- 修复非等距一维插值接近右节点时的小信号丢失，以及二维表末行、末列因浮点抵消返回错误值的问题。
- 新增主机端 `check_numerics` 目标，生成单、双精度 JSON 报告并在 CI 汇总。详见[数值精度回归](https://mcoder-lab.github.io/DPCK/verification/numerics/)。

### 破坏性变更（Breaking Changes）

- **移除 Kconfig 历史阶段兼容预设（`M1 / M2 / M3`）**：
  - 删除 `src/L3/app/Kconfig` 中的“旧配置兼容（M1/M2/M3 阶段预设）”菜单及 `DPC_CFG_M1 / M2 / M3` 符号；CMake、PIL（Zynq / F2837xS）与 CI 全面切换为基于实际功能符号（`MOD_*` / `APP_*`）与 `test/support/dpc_test_suites.h` 判定；
  - 清理 `configs/` 中 27 份历史 `*_m1/m2/m3_*_defconfig`，精简重构为按语义命名的规范预设（`host_all_defconfig`、`host_poly_defconfig`、`host_dab_only_defconfig`、`cortex_m4f_all_defconfig`、`cortex_m7f_all_defconfig`、`zynq7000_cpu0_all_defconfig`、`zynq7000_cpu1_all_defconfig`、`f2837xs_all_defconfig` 等）。
- **统一全线 L2/L3 故障位与 `clear_f32(NULL)` 契约**：
  - `include/L2/pe/protect/dpc_fault.h` 新增标准故障位 `DPC_FAULT_OVERTEMP (0x80)`、`DPC_FAULT_OVERSPEED (0x100)`、`DPC_FAULT_GRID_SYNC (0x200)`、`DPC_FAULT_HW_TRIP (0x400)`，并与 `dpc_app_common.h` 全位严格对齐；电机过速统一上报 `DPC_FAULT_OVERSPEED`；
  - 全线 23 个 L3 `*_clear_f32(NULL)` 统一返回 `DPC_ERR_PARAM`（修复历史部分模块返回 `DPC_ERR_STATE` 的不一致）。
- **`dpc_app_pwm_permitted()` 白名单收紧**：
  - 仅在 `SOFTSTART / RUN / STOPPING` 三个明确许可态返回 `1`，`INIT` 预充/校准态与非法状态值严格返回 `0` 禁止发 PWM。

### 新增（Added）

- **4 个高价值 L3 数字电源新拓扑（总模块数扩展至 121 个，L3 达 37 个）**：
  - `APP_LLC_FB`（`dpc_llc_fb_f32.h/.c`）：全桥 LLC 谐振变换器，集成高频移相软启动、归一化电压 PI 连续映射 PFM+PSM 混合调制、可选宽降压全/半桥滞回切模、轻载 Burst 门控与副边同步整流（SR）滞回使能；
  - `APP_BOOST`（`dpc_boost_f32.h/.c`）：同步升压 DC-DC，电压/电感电流双环 + `1 - Vin/Vout` 解析占空比前馈 + 预偏置软启动 + RHPZ 安全占空比上限（`<= 0.92`）；
  - `APP_CLLC`（`dpc_cllc_f32.h/.c`）：双向 CLLC 谐振变换器，正反向 PFM+PSM 调制、换向消磁全封波死区驻留（`DEAD_DWELL`）与原/副边主从桥互斥 SR 门控；
  - `APP_AFE_3PH`（`dpc_afe_3ph_f32.h/.c`）：三相两电平双向 PWM 整流器 / 有源前端（AFE），SRF-PLL + 双向母线外环 + dq 解耦电流内环 + L2 SVPWM 四象限能量回馈电网。
- **统一纯 C99 示例框架与 8 套面向 TI F28377S & Xilinx Zynq-7000 的准上板电源实战工程**：
  - 彻底移除 Python 内嵌 C 代码模板（删除 `example_templates.py`），全部 30 个单拓扑应用迁移至 `examples/apps/`，平台薄启动壳迁移至 `examples/launchers/{host,stm32,f28377s,zynq7000}/`，零外部 SDK 依赖；
  - 新增 **8 套准上板电源工程**（TI F28377S：全桥 LLC / 图腾柱 PFC / 双向 CLLC / 三相交错 Buck；Xilinx Zynq-7000：三相三电平 Vienna / 三相双向 AFE / 构网型 VSG PCS / 隔离双向 DAB EPS），均集成 `dpc_adc_cal + dpc_seq + dpc_app_common + dpc_ratediv + dpc_param_shadow + dpc_scope` 与 `DPC_BOARD_USE_SIM_PLANT` 仿真/实板一键切换开关；
  - `examples/catalog.json` 升级至 schema v2（共 42 套示例），纳入 `check_docs_sync.py` 与 `gcc -Werror` 自动化验证。
- **DPCK Studio 工作台重塑与 SEC-001 安全加固**：
  - 取消预设下拉框，默认 0 模块干净起步，新增「🧹 清空配置」；分类列统一左对齐并置顶高亮「上板实战」；右侧升级为可展开的 **L3→L2→L1 全层递归依赖树**（支持「仅按此示例纯净配置」与「保留已选补齐缺失依赖」），底部栏实时预览精确待导出内容；
  - 修复 SEC-001（`updater.py` / `exporters.py`）：对 `.dpck_project.json` 中的 `dpck_subdir` 与 `project_name` 实施严格白名单、防 `..` 路径穿越、防绝对路径及防符号链接/目录联接越界校验，并增补专项安全回归单测。
- **5 套 L3 端到端 Host 示例套件（覆盖公共框架及典型应用，接入 `tools/ci/check_examples.py` 自动验证）**：
  - `examples/host_common_framework/`：串联全部 6 个 L3 公共运行框架（`dpc_ratediv` + `dpc_seq` + `dpc_app_common` + `dpc_fsm` + `dpc_param_shadow` + `dpc_scope_f32`）与同步 Buck 闭环，覆盖预充禁发波、在线热改电压、瞬态故障自动恢复及 `.dpck` 录波导出；
  - `examples/host_dcdc_suite/`：覆盖 7 个 DC-DC 拓扑（含 Buck 预偏置软启、多相交错切相、FSBB 三区过渡、PSFB 轻载 Burst、DAB SPS/EPS、LLC PFM）；
  - `examples/host_pfc_dcac_suite/`：覆盖 6 个 PFC 与 DC-AC 拓扑（Boost PFC、Totem PFC、Vienna 中点平衡、Grid-Tie LVRT、Inv-1ph 离网 PR、VSG PCS 构网）；
  - `examples/host_energy_suite/`：覆盖全部 3 个新能源/储能拓扑（MPPT INC+限功率、多段充电器全流程、双向 DC-DC 过零切模）；
  - `examples/host_motor_suite/`：覆盖全部 11 个电机/传感/伺服/辨识模块（Enc/Hall/FOC/SMO/MTPA+FW/HFI/Servo/BLDC/Motor-ID）。
- **新增通用控制与调试能力接口**：
  - `dpc_hall_reset_f32()`、`dpc_enc_inc_reset_f32()` 状态复位接口；
  - `dpc_hall_cfg_f32_t` 与 `dpc_mc_bldc_cfg_f32_t` 新增可选 `hall_map[8]` 自定义霍尔码表（全零沿用默认 120° 码表）；
  - `dpc_scope_force_trigger_f32()` 手动强制触发与 `dpc_scope_abort_f32()` 安全中止接口。

### 修复（Fixed）

- **L3 安全停机确认与传感鲁棒性（L3-01 / L3-02 / L3-03）**：
  - `dpc_buck` / `dpc_mc_foc` / `dpc_mc_hall` / `dpc_mc_smo` 在 `in == NULL` 或 `enable > 1` 时保持 `armed = 1` 并复位内部状态，堵住绕过停机确认清故障的漏洞；
  - `dpc_hall_f32` 停转超时后归零转速并自然重同步（返回 `DPC_OK`，不再锁死重启），补齐空指针/未就绪防护并放宽高速 `omega_max` 上限至 `100000 rad/s`；
  - `dpc_enc_inc_f32` 补齐 `NULL / ready` 检查及 `count >= period` 模运算防无符号下溢。
- **L3 PFC / 并网控制环路加固（L3-05 / L3-06 / L3-10）**：
  - `dpc_boost_pfc` 外环抗饱和改在“前馈 + 反馈”总占空比限幅后判定，补齐 SOGI-PLL 有限性保护并放宽高压/大电流参数范围；`dpc_totem_pfc` 过零换向封波期冻结电压外环 PI 与软启动；
  - `dpc_vienna_pfc` 与 `dpc_grid_tie` 补齐 PLL 失锁防抖迟滞；Vienna 补齐电压圆方向抗饱和与 `<2%` 轻载中点 PI 冻结；Grid-Tie 改用欧氏电流圆 $\sqrt{I_{\lim}^2 - I_q^2}$ 分配 LVRT/HVRT 有功电流。
- **L3 电机无感/霍尔/参数辨识与 DC-DC 预偏置启动（L3-07 / L3-08 / L3-09 / L3-11 / L3-12）**：
  - `dpc_mc_hall` 补齐速度 PI 增益上限、转速一阶低通滤波与 `1.5×` 过速保护；`dpc_mc_smo` 优先检查 `transfer` 切闭环条件于 `if_timeout` 之前、切入闭环执行无扰积分接管并补齐 `CLOSED` 态过速保护；
  - `dpc_seq` 稳态 `RUN` 持续 `recovery_delay` 拍后自动清零 `retries_used`，并增加 `STOP → INIT` `disarm_req` 联锁；
  - `dpc_scope_f32` 在校验采样有限性后再清零抽取计数器，并在 `COMPLETE` 发布/读取两侧插入 `DPC_MEM_BARRIER()`；
  - `dpc_buck` / `dpc_fsbb` / `dpc_buck_il` / `dpc_psfb` 补齐预偏置输出电容软启播种（以 `dpc_softstart_reset_f32` 钳位 `vout ∈ [0, reference]` 起步，防止预充电容倒灌）；
  - `dpc_motor_id_f32` 电感回归改为物理缩尺 `di` 与 `(v - Rs*i)*Ts` 并采用 Kahan 补偿单精度累加（避免无硬双精度 MCU 引入软双精度库膨胀），电阻辨识增加 `vd > 0` 防护。

### 优化与变更（Changed）

- **L3 全层源码结构与中文工程注释标准化**：统一 L3 头文件与源文件的分区横幅、文件级 `@details` 架构说明、控制公式、状态转移条件与跨率并发契约注释，全仓通过 `check_code_style.py --check`。
- 版本号升级至 `2.0.0`（`CMakeLists.txt`、`include/L0/core/dpc_version.h`、`STUDIO_VERSION`；`dpc_version_get() == 0x00020000`），同步更新在线手册。Windows 用户可通过 `tools/docs/build_chm.py` 在本地构建离线手册。

---

## [1.6.0] - 2026-11-25

全面代码深度审计与工程加固版本：综合外部两轮审计清单与本轮独立全量源码审查，一次性修复 L1/L2 核心控制器、L3 电源/新能源/电机扩展应用及 Python 调试/导出/发版工具中的全部 P0–P3 缺陷，严格按语义化版本（SemVer）完成含结构体布局更新的次版本升级，并沉淀模块扩展审查清单防止同类问题复发。

### 新增（Added）

- **L2 真正无扰在线改参接口（`dpc_pi_update_cfg_bumpless_f32` / `_f64`）**：在给定当前有限误差下反算新积分初值以消除非零误差切参跳变，同时严格维持 `integ ∈ [min(0, out_min), max(0, out_max)]` 快环抗饱和不变式与溢出保护。
- **充电器 64 位整数节拍超时与计量饱和告警**：`dpc_charger_f32_t` 新增 `trk_ticks / elapsed_ticks / max_trk_ticks / max_chg_ticks`（彻底消除高频下 `f32` 累加 `2048 s` 停滞），新增 `DPC_CHG_ALARM_ENERGY_SAT` 告警位。
- **CMake 版本配置导出**：`CMakeLists.txt` 新增生成并安装 `dpckConfigVersion.cmake`（`SameMajorVersion`），支持下游 `find_package(dpck 1.6 REQUIRED)` 版本校验。
- **模块扩展工程审查清单**：新增 [docs/verification/extension_checklist.md](docs/verification/extension_checklist.md)，沉淀 L3 安全联锁、数值有限性、定点缩放、状态机切模与 Python 目录安全 10 条硬性门禁。

### 修复（Fixed）

- **L3 构网型 VSG / PCS（`dpc_vsg_pcs_f32`）**：
  - 修复 `p_lpf` / `q_lpf` 初始化 `ts` 与 `power_tau` 传参写反导致功率低通滤波失效的问题；
  - 修复预同步用额定值 `v_nom` 替代实测电容电压 `v_cap` 的缺陷，补齐本拍瞬时 `v_grid` / `v_cap` 向量幅值与相角新鲜度校验，拒绝未经预同步或网侧突变时的并网合闸。
- **L3 多段电池充电器（`dpc_charger_f32`）**：
  - 改用 64 位整数节拍计时，修复 `ts = 100 us` 时超时保护卡死在 `2048 s` 的安全缺陷；
  - 复充门限随温度补偿后的 `v_cv_t` 同向平移并钳位，消除高温下 `CC → CV → COMPLETE → CC` 振荡；
  - CV 截止判据增加 `i_bat >= 0` 与 `v_bat >= v_cv_t - v_cv_tol` 校验（防负电流误判充满），并将 `FLOAT` 浮充纳入 Wh/Ah 计量、不再吞掉能量累计饱和错误。
- **L3 双向 DC-DC（`dpc_bidir_dcdc_f32`）**：
  - 首次使能与电流斜坡输出均严格受动态功率限幅 `p_max / v_lv` 约束；
  - 补齐 `CURRENT / HV_REG / LV_REG` 模式切换比例项补偿，实现受积分边界保护的无扰切模。
- **L3 电源拓扑扩展（`FSBB / Buck_IL / PSFB / Inv_1ph / Vienna / Boost / DAB / LLC / Grid_Tie`）**：
  - 修复 `dpc_fsbb_f32` 三区过渡边界，保证全工作区 `duty_buck <= duty_buck_max` 且两端 C0 连续；
  - 统一 `FSBB / Buck_IL / PSFB / VSG / Inv_1ph` 在 `in == NULL` 或 `enable > 1` 时保持 `armed = 1`，杜绝绕过停机确认直接清故障；
  - 统一全线 L3 PI 增益上界（`<= 1e6`）与输出有限性兜底，修复 `dpc_inv_1ph_f32` 丢弃 `dpc_spwm_1ph_run_f32` 返回值及 `dpc_pi_adv_run_f32` 溢出污染积分的问题。
- **L3 电机/伺服与 MPPT（`HFI / BLDC / Servo / MTPA_FW / MPPT`）**：
  - 修复 `dpc_mc_hfi_f32` 极性辨识切入 `RUN` 未清零 `has_prev` 导致直流残余脉冲干扰首拍二阶高频解调的问题；
  - 修复 `dpc_mc_bldc_f32` 霍尔模式换相方向与转速符号直接绑定指令符号的反接制动风险，补齐 `v_phase` 过压上限与多步 `ramp_angle` 回绕；
  - 修复 `dpc_mc_servo_f32` 速度→位置切换以零初速重置 S 曲线规划器的问题；
  - 补齐 `dpc_mc_mtpa_fw_f32` 过速保护与跨率并发契约注释；修复 `dpc_mppt_f32` 全局阴影扫描未等 `v_ramp` 到位即采样的问题。
- **L2 定点 PI 与公共契约**：
  - 修复 `dpc_pi_q31` 在 `kp_shift / ki_shift > 0` 时“先除 `2^31` 再左移”丢失最多 15 bit 小误差精度的问题，改为 `2^(31 - shift)` 单步缩放；
  - 明确 `dpc_pi_update_cfg_*` 保持积分连续语义及 `dpc_param_shadow` 单核 SPSC 并发契约。
- **Python 工具链、文档与 CI/Release**：
  - `make_release.py` 禁止删除受保护目录及未加 `--force` 的非空输出目录，改为暂存原子提交、修复 `--allow-dirty` 源码包与平台包不一致、并按 `HEAD` 提交时间固定 ZIP 时间戳实现确定性 SHA-256；
  - DPCK Studio 全部 6 种导出器改为暂存校验成功后再备份/替换目标目录，导出失败自动回滚不丢用户数据；
  - `dpck_tools.debug` 协议层补齐 `depth <= 65535 / decimation >= 1 / fs_hz > 0 / pre_trigger < depth` 显式校验，Bode 分析补齐相位解缠（`unwrap`）与空通道防护；
  - `build_chm.py` 改用独立临时暂存目录并补收录 `docs/porting/cortex_m.md`；`.github/workflows/release.yml` 增加发布前 CMake/CTest 验证并拒绝 `--clobber` 覆写已有 tag 资产；`.gitignore` 增补 `/vitis_pid*.str`。
- 版本号升级至 `1.6.0`（`CMakeLists.txt`、`include/L0/core/dpc_version.h`、`STUDIO_VERSION`、`modules.json`；`dpc_version_get() == 0x00010600`）。

---

## [1.5.0] - 2026-11-24

核心实时性能优化、无扰在线调参、Q15/Q31 定点核落地、**ARM Cortex-M（STM32G4 / F4 / H7）移植层**、**DPCK Studio 可视化配置与一键工程导出工具**与开源工程化体系升级：完成 **8 项深度架构与验证增强**（内联数学后端与原生 `sincos` 加速、L1/L2 核心控制器无扰在线改参、高压/高速工程参数边界放宽、Q15/Q31 定点核心核、L3 统一生命周期状态与故障契约、SSOT 模块元数据单点真相源、跨平台 23 模块性能基准报告、非理想硬件效应高保真 SIL 鲁棒性套件），全面升级四大目标平台开发体验与在线文档站。

### 新增（Added）

- **ARM Cortex-M（STM32G4 / F4 / H7）移植层与 CI 交叉编译门禁**
  - 新增 `PLATFORM_CORTEX_M`（`port/cortex_m/dpc_barrier.c`，支持 GCC / ArmClang AC6 / IAR EWARM），提供 `CORTEX_M_M4F`（STM32G4 / F4 单精度 FPv4-SP）、`CORTEX_M_M7F_DP`（STM32H7 硬件双精度 FPv5-D16，默认启用 f64）与 `CORTEX_M_M7F_SP` 子选项，默认采用内联多项式三角后端与 `.RamFunc` 快速代码段。
  - 新增 `cmake/toolchains/arm-cortex-m4f-none-eabi.cmake`、`arm-cortex-m7f-none-eabi.cmake`、5 套官方 Cortex-M `defconfig` 预设与移植指南 [docs/porting/cortex_m.md](docs/porting/cortex_m.md)，并接入 CI 交叉编译与 Release 预导出包。
- **DPCK Studio 桌面可视化配置与一键导出工具（`DPCK_Studio.bat`）**
  - 零命令行 3 步向导：四平台一键切换（TI F28377S / Xilinx Zynq-7000 / STM32 Cortex-M / PC Host）、内置常用参数快捷开关（`f64` / `RAMFUNC` / MCU 内核 / Zynq 核 / CLA1）、一键弹窗调用 `guiconfig`、本机工具链检测与 `dpc_autoconf.h` 实时预览。
  - 一键导出默认 UTF-8 编码的自包含 **TI CCS 12.x `.projectspec`**、**Xilinx Vitis Workspace**（含 `open_in_vitis.bat` 与直开按钮）、**ARM Cortex-M / STM32 工程包**（兼容 STM32CubeIDE / CubeMX CMake / Keil AC6 / IAR）与 **PC Host CMake** 工程。
- **GitHub Pages 在线文档站与双语开源体系**
  - 新增中英文双语 README、亮/暗双主题矢量架构图与 DPCK Studio 实机截图，上线 MkDocs Material 在线文档站（[https://mcoder-lab.github.io/DPCK/](https://mcoder-lab.github.io/DPCK/)），补齐 `CONTRIBUTING.md`、`SECURITY.md` 与 Issue/PR 模板。
- **Q15/Q31 零浮点定点核心套件（L1/L2）**
  - `MOD_QMATH`（`include/L1/math/dpc_qmath.h`）：饱和 Q15/Q31 算术、65 点四分之一波查表插值 `dpc_trig_sincos_q15`、Q15 Clarke/Park/反 Park 变换与标幺浮点互转。
  - `MOD_PI_Q31`（`include/L2/ctrl/controller/dpc_pi_q31.h`）：64 位累加、支持 `shift` 增益缩放、条件积分抗饱和与无扰改参的 Q31 并联 PI。
  - `MOD_SVPWM_Q15`（`include/L2/pe/modulation/dpc_svpwm_q15.h`）：零浮点、零除法 Q15 极值零序注入三相两电平 SVPWM。
- **L1/L2 无扰在线改参接口（`update_cfg`）**
  - 为 `PI`、`PI_ADV`、`2DOF PID`、`PR`、`2P2Z`、`3P3Z`、`Notch`、`Biquad`、`LPF1`（BE + Tustin）共 9 个核心控制器/滤波器新增 `dpc_*_update_cfg_f32` 及自动镜像的 `_f64` 接口，校验通过后仅更新离散系数与限幅而保留积分/延时状态，非法参数自动回滚，可与 `dpc_param_shadow` 无缝配合实现在线增益调度。
- **L3 统一生命周期与标准故障契约（`MOD_APP_COMMON`）**
  - 新增 `include/L3/app/common/dpc_app_common.h`：提供标准 `IDLE / INIT / SOFTSTART / RUN / STOPPING / FAULT` 状态机、低 7 位对齐 `DPC_FAULT_*` 的跨拓扑统一故障掩码与安全复归仲裁，并在 L1/L2 内联热路径全面扩充 `DPC_ASSERT` 指针契约。
- **SSOT 模块元数据系统、性能基准与非理想硬件 SIL 套件**
  - 新增 `modules.json` 与 `tools/meta/sync_modules.py`（自动生成与校验 `include/dpck.h` 及 117 个模块元数据一致）。
  - 新增 `benchmark/bench_all_modules.c`、`tools/bench/run_benchmarks.py` 与手册第 9 章 `docs/manual/08_performance_benchmarks.md`（23 个 L1/L2/L3 与定点热路径 `libm` vs 内联 `POLY` 实测耗时与周期对比）。
  - 新增 `test/unit/L2/test_dpc_opt_suite.c`（CTest `opt_core_enhancements`）与 `test/unit/L3/app/test_dpc_nonideal_sil.c`（CTest `l3_nonideal_sil`，覆盖 1.5 拍延迟、12-bit ADC 量化/噪声、死区压降、±30% 参数失配、LVRT 与负载阶跃）。

### 优化与变更（Changed）

- **内联数学后端与原生 `sincos`（#2）**：`dpc_math_backend.h` 新增 `dpc_port_sincos_fast_f32` / `dpc_port_cos_fast_f32` / `dpc_port_sqrt_fast_f32`，C28x TMU 直接内联 `__sinpuf32` + `__cospuf32` + `__sqrt`，多项式/CLA 单次象限反射联合计算（Host 实测 `dpc_trig_sincos_f32` 提速 **27.5×**，`SRF-PLL` **10×**，`SOGI-PLL` **16.2×**，`PMSM FOC` **2.9×**，`Vienna PFC` **4.4×**）。
- **高压/高速工程参数边界放宽（#4）**：放宽 `PID`、`PR`、`Notch`、`ADRC`、`GainSched`、`FF`、`SMC`、`Deadbeat`、`Repetitive`、`ATO`、`EKF`、`FIR`、`Goertzel`、`SDFT`、`Poly` 原先过窄的 `1000/2000/400` 硬上限至高压/高速工程量程（同时保留 Nyquist 与有限性保护）。
- **IDE 示例自包含化**：`examples/ccs_f28377s/dpck_f28377s_demo.projectspec` 改为 100% `action="copy"` 零外链自包含工程（新增独立便携导出 `--export-standalone` 与纯 C 看门狗关闭、GS11 勘误对齐）；`examples/vitis_zynq7020/scripts/create_vitis_workspace.tcl` 改为工作空间相对包含路径并同时配置 Debug/Release。
- 版本号升级至 `1.5.0`（`CMakeLists.txt`、`include/L0/core/dpc_version.h`；`dpc_version_get() == 0x00010500`），保持 `1.x` 公开 C API 向后兼容。

---

## [1.4.0] - 2026-11-21

L3 高端电机控制与工业伺服扩展 + 全库 Kconfig/文档/CHM 体系深度重构：新增 **4 个高端电机与伺服 L3 应用**（IPMSM MTPA+弱磁扩速+过调制、工业三环位置伺服、HFI 零低速无感+SMO 全速域融合、BLDC 霍尔/ZCD 无感六步驱动），使 L3 扩展至 **5 个公共框架 + 16 个电源/新能源应用 + 8 个电机/伺服应用**；同步重整 L2/L3 Kconfig 菜单层次并全面扩充 L1–L3 原理详解文档与离线 CHM API 手册。

### 新增（Added）

- **L3 高端电机与工业伺服应用（`include/L3/app/motor/{foc,servo,bldc}/` & `src/L3/app/motor/{foc,servo,bldc}/`）**
  - `APP_MC_MTPA_FW`（`dpc_mc_mtpa_fw_f32`）：凸极 IPMSM 解析 MTPA 分配、电压极限圆闭环弱磁扩速（含定子电流圆约束）与 Holtz 双模过调制（`MOD_OVERMOD`）衔接。
  - `APP_MC_SERVO`（`dpc_mc_servo_f32`）：工业三环位置伺服，集成 `MOD_SCURVE` 轨迹规划、位置/速度/电流三环串级、速度与加速度前馈、双级可配置 `MOD_NOTCH` 机械谐振陷波、位置/速度/转矩三模式无扰切换与跟随误差超限保护。
  - `APP_MC_HFI`（`dpc_mc_hfi_f32`）：高频脉振方波注入（HFI）零/低速无感 FOC，采用三点二阶差分解调抑制基波斜率串扰、磁路饱和脉冲 N/S 极性辨识与 `±π` 翻转，并在 `[omega_blend_lo, omega_blend_hi]` 区间与 `MOD_SMO` 平滑加权融合同时撤出高频注入。
  - `APP_MC_BLDC`（`dpc_mc_bldc_f32`）：BLDC 六步方波驱动，支持 120° 霍尔正反转换相与反电势过零（ZCD）无感 `ALIGN → RAMP → CLOSED` 30° 延时换相、消磁屏蔽、堵转超时与速度/母线电流双环。
- **详细工程参考手册与专题设计文档**
  - 新增 [docs/manual/06_l1_l2_algorithm_reference.md](docs/manual/06_l1_l2_algorithm_reference.md)（79 个 L1/L2 模块按功能详述原理公式、离散化边界与整定法则）。
  - 新增 [docs/manual/07_l3_application_reference.md](docs/manual/07_l3_application_reference.md)（5 个框架 + 24 个电源/新能源/电机应用逐一详述控制闭环结构、调用时序与硬件边界）。
  - 新增 [docs/algorithms/L3/app/motor_ext.md](docs/algorithms/L3/app/motor_ext.md) 与物理闭环 SIL 测试套件 `test/unit/L3/app/motor/test_dpc_motor_ext.c`（CTest `l3_motor_ext`）。

### 优化与变更（Changed）

- **Kconfig 分类彻底梳理**：
  - 消除 `src/L2/ctrl/observer/Kconfig` 中遗留的内部批次菜单名 `"B6 独立同步与信号观测"`，按功能重整为“电网锁相与测频 / 角度与电机状态观测 / 频率响应与自整定”三大清晰子菜单。
  - 将 `src/L3/app/power/` 下原先平铺及错位的配置项（如单相逆变位于三相并网菜单下）重整为 **DC-DC / PFC / DC-AC / 新能源与电池管理** 4 个独立子菜单，将 `src/L3/app/motor/` 重整为 **传感器 / FOC / 工业伺服 / BLDC / 参数辨识** 5 个清晰子菜单。
- **CHM 离线手册全面升级（`tools/docs/build_chm.py`）**：
  - 按功能子目录分层展示 L2 观测器、L3 电源（4 子目录）与 L3 电机（4 子目录），彻底消除平铺杂乱与 28 字符硬截断断词问题；
  - 每个 C API 页面自动融合 Kconfig 开关、菜单路径、自动依赖、完整多行工程说明、结构化参数表（方向/参数名/含义）与直达第 6/7 章原理详解的跳转链接。
- 版本号升级至 `1.4.0`（`CMakeLists.txt`、`include/L0/core/dpc_version.h`；`dpc_version_get() == 0x00010400`），保持 `1.x` 公开 C API 向后兼容。

---

## [1.3.0] - 2026-11-21

L3 新能源、电池管理与三相三电平整流扩展：新增 **4 个新能源与大功率充电桩核心应用模块**（光伏 MPPT、多段电池充电器、双向充放电同步 Buck/Boost DC-DC、三相三电平 Vienna 整流器），使 L3 电源与新能源参考应用扩充至 **16 个**（总 L3 应用达 **20 个**，加上 5 个 L3 公共框架组件），全部独立 Kconfig 可裁剪并通过物理平均模型闭环 SIL 与四平台交叉回归。

### 新增（Added）

- **L3 新能源、电池管理与三电平 PFC（`include/L3/app/power/{energy,pfc}/` & `src/L3/app/power/{energy,pfc}/`）**
  - `APP_MPPT`（`dpc_mppt_f32`）：光伏最大功率点追踪电压参考发生器，支持 P&O 扰动观察、变步长电导增量（INC）、局部遮挡全局电压扫描（周期或按需触发）与调度限功率回退，内置 `MOD_LPF1` 滤波、`MOD_RAMP` 斜坡限速与过压/过流锁存保护。
  - `APP_CHARGER`（`dpc_charger_f32`）：多段电池充电器（Trickle → CC → CV → Float → Complete / 自动复充状态机），支持电压温度补偿、`MOD_DERATE` 高温降额、低温/高温关断保护、涓流与总充电超时保护，以及 `MOD_ENERGY` + Kahan 补偿瓦时（Wh）/安时（Ah）累计。
  - `APP_BIDIR_DCDC`（`dpc_bidir_dcdc_f32`）：双向充放电同步半桥 Buck/Boost DC-DC，采用单一连续上管占空比实现充/放电电流过零无扰切换，支持恒流 / 高压母线稳压 / 低压电池稳压三模式无扰切换、`MOD_RAMP` 斜坡与实时充放电功率限幅。
  - `APP_VIENNA_PFC`（`dpc_vienna_pfc_f32`）：三相三电平 Vienna 整流器，集成 `MOD_SRF_PLL` 锁相、总直流母线电压外环、分裂母线中点电位平衡 PI 零序注入、dq 解耦电流内环与三相双向开关导通占空比（`1 - |m|`）及电流极性掩码输出。
- **验证与文档**
  - 新增 `test/unit/L3/app/power/test_dpc_energy_vienna.c`（CTest `l3_energy_vienna`，覆盖非线性和局部遮挡 PV 曲线、完整电池充放电周期、双向半桥过零与高压母线回馈稳压、三相 380 Vrms / 800 V 分裂母线 60 V 失衡自平衡至 `< 3 V` 与全量故障注入/恢复）。
  - 新增算法参考文档 [docs/algorithms/L3/app/energy_vienna.md](docs/algorithms/L3/app/energy_vienna.md)，同步更新用户手册 [02_modules_catalog.md](docs/manual/02_modules_catalog.md)、[docs/index.md](docs/index.md) 与离线 CHM（120 个 C API 参考页）。

### 变更（Changed）

- 版本号升级至 `1.3.0`（`CMakeLists.txt`、`include/L0/core/dpc_version.h`；`dpc_version_get() == 0x00010300`），保持 `1.x` 公开 C API 完全向后兼容。

---

## [1.2.0] - 2026-11-21

L3 数字电源应用层主线扩展：新增 **5 个工业级数字电源拓扑模块**（四开关升降压 FSBB、2–4 相交错均流 Buck、移相全桥 PSFB、单相离/并网逆变器、三相构网型逆变器 / 储能 PCS），使 L3 数字电源应用由 7 个扩充至 **12 个**（总 L3 应用达 **16 个**），全部独立 Kconfig 可裁剪并通过物理平均模型闭环 SIL 与四平台交叉回归。

### 新增（Added）

- **L3 数字电源拓扑扩展（`include/L3/app/power/` & `src/L3/app/power/`）**
  - `APP_FSBB`（`dpc_fsbb_f32`）：四开关升降压变换器，统一控制量与 Buck / Buck-Boost / Boost 三区 C⁰ 平滑重叠切换、电压/电感电流双环、软启动与锁存故障保护。
  - `APP_BUCK_IL`（`dpc_buck_il_f32`）：2–4 相交错并联 Buck，公共电压外环、每相独立均流内环、L2 `dpc_interleave_f32` 均匀相位重排，以及“重载瞬态快加相 + 轻载防抖减相”动态相数管理。
  - `APP_PSFB`（`dpc_psfb_f32`）：移相全桥隔离 DC-DC，电压/电流双环移相输出、软启动、轻载 `dpc_burst_f32` 迟滞休眠与原副边双侧过流/互锁保护。
  - `APP_INV_1PH`（`dpc_inv_1ph_f32`）：单相全桥逆变器，支持离网模式（`dpc_sinegen` + PR 电压/电流双环）与并网模式（`dpc_sogi_pll` 锁定确认 + 有功/无功电流 PR 环），输出单极性/双极性 SPWM。
  - `APP_VSG_PCS`（`dpc_vsg_pcs_f32`）：三相构网型逆变器 / 储能 PCS，含 VSG 摇摆方程、Q-V 无功下垂、dq 虚拟阻抗、`dpc_dsogi_pll` PCC 正序预同步（`sync_ready` 同期判据）及双环 SVPWM。
- **验证与文档**
  - 新增 `test/unit/L3/app/power/test_dpc_power_ext.c`（CTest `l3_power_ext`，覆盖 5 个拓扑物理平均模型闭环、三区切换、不对称 DCR 均流与切相/加相、Burst 休眠、并网 SOGI-PLL 锁相注入、VSG 频率下垂与预同步及全量故障注入/恢复）。
  - 新增算法参考文档 [docs/algorithms/L3/app/power_ext.md](docs/algorithms/L3/app/power_ext.md)，同步更新用户手册 [02_modules_catalog.md](docs/manual/02_modules_catalog.md) 与离线 CHM（116 个 C API 参考页）。

### 变更（Changed）

- 版本号升级至 `1.2.0`（`CMakeLists.txt`、`include/L0/core/dpc_version.h`；`dpc_version_get() == 0x00010200`），保持 `1.x` 公开 C API 完全向后兼容。

---

## [1.1.0] - 2026-11-21

聚焦工程落地与调试效率：交付面向 **Xilinx Vitis 2021.1**（基于 `fpga/test_002.xsa`）与 **TI Code Composer Studio 12.8.0**（C28x + CLA1）的原生可打开示例工程、两套 Host 端到端 CMake 闭环示例、跨平台轻量调试帧协议与 Python 示波/扫频/调参上位机工具链，并将示例与 `cppcheck` 静态分析接入 CI。

### 新增（Added）

- **端到端示例工程（`examples/`）**
  - [examples/vitis_zynq7020/](examples/vitis_zynq7020/README.md)：基于 `fpga/test_002.xsa`（`XC7Z020CLG400-2`）的 **Xilinx Vitis 2021.1** 原生工程生成器（`build_vitis_project.py` + `create_vitis_workspace.tcl`），实测由 Vitis 2021.1 `xsct` 一次生成完整 Standalone 平台并编译出 `dpck_zynq7020_demo.elf`（20 kHz `XScuTimer` 中断 + Buck 闭环 + FSM/RateDiv/ParamShadow/Scope + XSCT 录波导出）。
  - [examples/ccs_f28377s/](examples/ccs_f28377s/README.md)：面向 **TI Code Composer Studio 12.8.0** 的零外部 SDK 依赖官方 `.projectspec` 工程（`dpck_f28377s_demo.projectspec` + `cmd/dpck_f28377s_ram.cmd` + `TMS320F28377S.ccxml`），含 C28x 主环与 `Cla1Task1`（CLA PI + FOC 电流环），已通过 TI `cl2000 --emit_warnings_as_errors` 实测编译链接产出 `dpck_f28377s_demo.out`。
  - [examples/host_buck_sim/](examples/host_buck_sim/README.md) 与 [examples/host_foc_dual_loop/](examples/host_foc_dual_loop/README.md)：基于外部 `find_package(dpck CONFIG REQUIRED)` 的同步 Buck（含 8 频点 FRA 扫频）与编码器 PMSM FOC 双环 + L3 公共框架完整示例。
- **跨平台轻量调试帧协议与 Python 上位机工具（`dpck_tools.debug`）**
  - [examples/common/dpc_dbg_proto.h](examples/common/dpc_dbg_proto.h)：32 位定宽字封装、CRC-16/CCITT 校验，兼容 Host / ARM Cortex-A9 / TI C28x（16 位字寻址），统一承载 `SCOPE` / `FRA` / `PARAM` 三类调试帧。
  - `python -m dpck_tools.debug {scope,fra,param}`：零依赖离线交互式 SVG/HTML 波形图与 Bode 图生成器、自动穿越频率/相位裕度/增益裕度插值、直接联动 `dpck_tools.design` 输出 C99 2P2Z/3P3Z 补偿器代码，以及面向 `dpc_param_shadow` 的参数帧编解码与串口发送支持。
- **手册与自动化门禁升级**
  - 新增用户手册第 5 章 [docs/manual/05_examples_and_debug_tools.md](docs/manual/05_examples_and_debug_tools.md) 并同步收录进 `dpck_v1.1.0_manual.chm`。
  - 新增 `tools/ci/test_debug_tools.py`（5 项单测）与 `tools/ci/check_examples.py` 端到端回归脚本，并在 `.github/workflows/m0.yml` 接入 `check_examples.py` 与 `cppcheck` 静态检查。

### 变更（Changed）

- 版本号升级至 `1.1.0`（`CMakeLists.txt`、`include/L0/core/dpc_version.h`；`dpc_version_get() == 0x00010100`），保持 `v1.0.0` 全部公开 C API 完全向后兼容。

---

## [1.0.0] - 2026-11-20

DPCK 首个正式版本发布：完成 L0–L2 全量基础算法库（79 个可独立裁剪模块，支持 f32 主源与自动生成 f64 镜像）、L3 公共运行框架（5 个模块）与 11 个电源/电机参考应用、离线补偿器设计工具链、Python `ctypes` 联合仿真绑定、离线 CHM 用户与 API 手册，以及 Host（MinGW GCC / MSVC）/ Zynq-7000（QEMU + **XC7Z020 真实开发板 PS-only 168/168 全通过**）/ TI F28377S（C28x + CLA1）跨平台验证闭环。

### 新增（Added）

- **L0 核心与移植层**
  - 统一 ABI、状态码、非有限值检测（`dpc_isfinite_*`）、次正规数冲零策略（`dpc_flush_tiny_*`）、编译器与内存屏障抽象、调试断言分级、语义化版本与配置 SHA-256 哈希（`dpc_version_get()`、`dpc_config_hash()`）。
  - 跨平台数学后端：`libm`、通用多项式、Zynq ARM VFPv3、TI F28377S TMU0/FPU32。
- **L1 基础数学与 DSP 算法（23 个独立可裁剪模块，含 f32/f64）**
  - `L1/math`（10 个）：常量、限幅/死区、角度回绕、三角/反三角、开方/倒数开方、1D/2D 查表插值、Horner 多项式、2×2/3×3/4×4 矩阵、在线统计（Welford）。
  - `L1/dsp`（13 个）：Clarke/Park 坐标变换、LPF1/HPF1、Biquad（DF2T）、FIR、滑动平均、3/5 点中值、平滑微分、积分器、一维卡尔曼、Goertzel、SDFT 单频滑动 DFT、三相对称分量。
- **L2 通用控制、观测、调制、测量与保护（56 个独立可裁剪模块，含 f32/f64）**
  - 控制器与参考（16 个）：抗饱和 PI/高级 PI、2DOF PID、2P2Z、3P3Z、PR、Notch 陷波、周期重复控制、ADRC、SMC、无差拍、线性前馈、增益调度；斜坡、软启动、S 曲线、连续正弦发生器。
  - 同步与观测器（15 个）：SRF-PLL、SOGI、SOGI-PLL、SOGI-FLL、DSOGI-PLL、DDSRF-PLL、周期频率计、ATO、SMO、磁链观测器、EKF、Luenberger、DOB、FRA 扫频、继电反馈辨识。
  - 通用调制（13 个）：SVPWM、SPWM、最小脉宽限制、死区补偿、DPWM、三次谐波注入 THI、Holtz 过调制、SPS/EPS 移相、PFM、交错并联、Burst 迟滞门控、展频抖动 Dither。
  - 测量与保护（12 个）：ADC 标定、RMS、有功功率/PF、Kahan 电能累积、过零检测、THD、NTC 温度标定；故障锁存、滞回阈值、I²t 热积累、温度降额、传感器合理性检查。
- **L3 公共运行框架与电源/电机控制应用**
  - `L3/app/common`（5 个独立模块）：表驱动有限状态机（`MOD_FSM`）、多速率分频调度（`MOD_RATEDIV`）、双缓冲无锁参数影子提交（`MOD_PARAM_SHADOW`）、多步上电/下电时序器（`MOD_SEQ`）、4 通道环形触发示波录波器（`MOD_SCOPE`）。
  - `L3/app/power` 与 `L3/app/motor`（11 个参考软件应用 + 3 个可复用电机子模块）：Buck（电压/电流双模式）、桥式 Boost PFC、无桥图腾柱 PFC、DAB SPS/EPS、LLC（变频软启动 + Burst）、三相并网电流环、编码器/Hall/SMO 无感 PMSM FOC、电机参数自辨识与 PI 自整定。
- **面向使用者的完整手册与工具链**
  - 新增 4 篇零内部黑话的用户手册（[docs/manual/](docs/manual/01_architecture.md)：架构与设计原则、模块功能全览、配置裁剪与工程集成、经编译验证的 C 实战范例）。
  - 基于 Kconfig 的唯一配置源（`menuconfig` / `guiconfig` / `exportdefconfig` / `savedefconfig`）与 `tools/export/dpc_export.py`（CCS/Vitis 源码一键导出）。
  - 纯 Python 离线补偿器综合工具 `python -m dpck_tools.design`（PI、K-factor 预畸变 Tustin Type II / 2P2Z、Type III / 3P3Z、PR、Notch 及 C99 结构体代码生成）。
  - Python `ctypes` 动态库实时闭环联合仿真绑定（`bindings/python/dpck_ctypes.py` + `dpc_py_shim.c`）。
  - Windows 离线 CHM 用户与 API 参考手册构建器（`tools/docs/build_chm.py`）与一键发布打包脚本（`tools/release/make_release.py`）。

### 验证摘要（Verification）

- **Zynq-7020 真实开发板（PS-only，基线提交 `4525081`）**：在 `XC7Z020CLG400-2`（666.667 MHz Cortex-A9，Vitis 2021.1 GCC 10.2 hard-float VFPv3）上实跑 **168/168 主功能用例 PASS**，PI 批量平均 `39.0937 ns/次`、FOC 电流环 `540.7082 ns/次`，故障注入与 1,000 次恢复 PASS，10/10 闭环与 DDR/Cache 及 5–40 kHz 定时 PASS，20 kHz 100 万次真实 PS 中断长跑（0 超期/积压）PASS，CPU0+CPU1 双核 DDR 竞争 PASS，13/13 证据通过独立只读审计（详见 [Zynq-7020 实板测试报告](docs/verification/zynq7020_ps_board.md)）。
- **Host 与交叉编译回归**：MinGW GCC 8.1.0 **99/99 CTest PASS**（开启浮点陷阱，L0–L2 覆盖率行 99.72% / 分支 96.47%，L3 行 94.97%）；MSVC 2019 `/std:c11 /W4 /WX /fp:strict` **99/99 PASS**；`cmake --install` + 外部 `find_package(dpck)` f32/f64 双模式 PASS；Zynq-7000 CPU0/CPU1 + QEMU PASS；TI F28377S C28x + CLA1 + C2000Ware RAM PIL 编译链接 PASS；20/20 Python CI 测试 PASS。

### 变更（Changed）

- 将版本号由 `0.1.0` 升级至 `1.0.0`（`CMakeLists.txt`、`include/L0/core/dpc_version.h`）。
- 将四份顶层工程规范文档（`DPCK_Architecture_Plan.md`、`DPCK_Decisions.md`、`DPCK_Coding_Standard.md`、`DPCK_Kconfig.md`）统一收归至 `docs/spec/` 并同步更新全仓引用。
- 重构 `README.md` 为面向使用者的正式版本首页，新增文档总导航 [docs/index.md](docs/index.md) 与发布打包工具。

### 已知边界与安全声明（Limitations & Safety）

- 当前全部硬件测试均属 **PS-only 软件上板验收** 或交叉编译/QEMU 验证；**尚未覆盖真实 ADC/PL/PWM 外设、高压功率级、硬件 Trip Zone 保护、ZVS/磁芯饱和、并网合规认证、形式化 WCET 与外部 MISRA 工具人工签收**。在接入真实功率硬件前必须完成独立硬件安全验证。
