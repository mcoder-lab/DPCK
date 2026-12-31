# DPCK 2.1 → 3.0 演进路线规划规范

> 版本：v1.0 日期：2026-12-30 状态：**已批准**
> 依据：`docs/spec/DPCK_Decisions.md`（`D1`–`D21`）。

---

## 1. 战略定位

DPCK 面向全球数字电源与储能并网领域，构建由以下四部分组成的开源标准技术底座：

1. **零寄存器实时控制算法核（`L0`–`L3`）**：覆盖 DC-DC、AC-DC、DC-AC 与构网型储能（GFM）工业量产级控制、观测、调制与软件保护算法。
2. **示例内自包含硅片级外设驱动（`examples/board_*/bsp/`）**：在不污染核心库顶层目录的前提下，于真机标杆工程内沉淀经过真实功率硬件验证的载波同步、零毛刺比较装载、波谷静默采样、片内比较器数字滤波与异步硬件封波实现。
3. **三线协同开关级仿真生态（`sim/` & `tools/export/`）**：融合内置逐周期开关级 C99 快速功率级求解器、工业 EDA（QSPICE / PLECS / Simulink）控制块一键导出器与全量自动生成 Python 绑定。
4. **高性能原生桌面实时工作台（`PySide6` + `PyQtGraph`）**：基于双通道统一诊断底座（仿真器零停机内存邮箱 + 隔离串口/CAN 帧流），提供 60 fps 实时示波、故障黑匣子回放、在线无扰调参与实板在线 FRA 环路扫频自动整定闭环。

---

## 2. 四期里程碑交付计划

### 2.1 `v2.1` —— 真机标杆工程、硅片级参考驱动与零停机诊断底座

- **核心库新增模块**：
  - `L1/dsp`：`MOD_GLITCH_MAVG`（三点中值抗开关毛刺 + 定长展开无漂移均值滤波器，支持 CPU/CLA1 内联与 `f64` 自动镜像）；
  - `L3/app/power/dcdc`：`APP_BUCK_CVCC` 与 `CLA_MOD_BUCK_CVCC`（1–4 相交错并联可编程 CV/CC 同步 Buck 直流源控制器，含主模式优先迟滞仲裁、未选中环路跟踪抗饱和、三次 S 曲线无除法软启动与预偏置防倒灌播种）；
  - `L3/app/common`：`MOD_DIAG_MAILBOX`（32 位定宽双序号无锁实时遥测、WCET 统计、首次故障黑匣子快照与调试器零停机录波控制邮箱）。
- **自包含硬件外设驱动与真机实战示例**：
  - 新增 `examples/board_f28377s_buck_cvcc/` 真机标杆工程，在其内部 `bsp/` 与 `cmd/` 子目录中自包含提供模块化 F2837xS 硅片级驱动（200 MHz 时钟/Flash、多相精确锁相零毛刺 ePWM、OTP 修调装载混合 16/12-bit ADC、CMPSS 数字滤波异步 OST 硬封波、CPU↔CLA1 双序号无锁通信）；
  - 支持裸核心板安全禁波 50 kHz CLA1 时序自检、三相交错功率板带电闭环以及 PC 主机 RL+C 闭环自检三模式，接入 `DPCK Studio` 一键导出与 `cl2000` 隔离编译链接验证。

### 2.2 `v2.2` —— 逐周期开关级虚拟实验室、EDA 联仿与全量 Python 绑定

- **逐周期开关级 C99 求解器**：建模载波比较、影子装载时刻、死区 $C_{\text{oss}}$ 充放电 ZVS 软开关判据、电感非线性磁饱和 $L(i)$ 与波峰/波谷 ADC 采样混叠，覆盖交错 Buck、LLC/CLLC、DAB、图腾柱 PFC 与并网逆变器。
- **工业 EDA 控制块导出**：支持一键封装导出 QSPICE C-Block DLL、PLECS DLL 与 MATLAB/Simulink S-Function。
- **全量 Python 绑定**：基于 `modules.json` 自动生成全库模块 C ABI 封装、`.pyi` 类型标注与 PyPI Wheel 构建体系（`pip install dpck`）。

### 2.3 `v2.3` —— 三大电源板块工业 SOTA 算法与新一代芯片硬件加速

- **DC-DC 深化**：`DAB` 在线三重移相（TPS）最小电流应力/全范围 ZVS 轨迹；`LLC_FB / CLLC` 简化最优轨迹控制（OTC）、自适应同步整流（SR）与防偏磁；`PSFB` 自适应 ZVS 死区；`FSBB` 四模式软开关最小有效值电流调制；`MOD_PCMC_SLOPE` 峰值电流模数字斜坡补偿。
- **AC-DC 深化**：`Totem_PFC` 工频过零前馈软展开、PLL 相角补偿与 CRM/TCM 变频 ZVS；新增单相双向图腾柱 AFE（V2G / OBC）与多相交错切相 PFC；`AFE_3PH / Vienna` 升级不平衡电网正负序双 dq 解耦与 LCL 有源阻尼。
- **DC-AC 与构网深化**：`VSG_PCS` 圆形/椭圆相电流限幅、暂态虚拟阻抗防功角失稳与 LVRT/ZVRT 故障穿越；新增三电平 I-NPC / T-Type 逆变器与三相四线制 `dq0` 不平衡带载控制；单相逆变融合 `PR + 重复控制` 非线性负载谐波抑制与并离网无缝切换。
- **数学后端与新硬件平台**：Remez Minimax 等波纹多项式替换 Taylor 展开；补齐 `CLA_MOD_2P2Z`、`CLA_MOD_3P3Z`、`CLA_MOD_SOGI_PLL`；扩展新一代 C2000（`F28003x / F28004x / F28P65x`）；深化 `STM32G474` 硬件 `CORDIC`、`FMAC` 与 `bsp/stm32_g4_hrtim/` 真机工程。

### 2.4 `v3.0` —— `PySide6 + PyQtGraph` 实时工作台、功能安全基元与生态分发

- **新一代桌面工作台**：无头核心引擎 `dpck_tools.engine` 与 `PySide6 + PyQtGraph` 视图解耦，集成矢量控制框图配置器、60 fps 实时滚动示波器/FFT/黑匣子回放，以及**实板在线 FRA 扫频 → 交互式零极点综合 → `MOD_PARAM_SHADOW` 热下发**闭环。
- **功能安全与质量硬门禁**：硬件比较器/封波链路开机自检（BIST）模板、双通道采样冗余互校验、控制流签名/心跳监控与参数 CRC 巡检；CI 启用自动化 MISRA C:2012 全量扫描与静态栈深/WCET 周期账本。
- **一键分发体系**：自动化构建发布 Windows 免安装便携工作台 `.exe`、PyPI 官方包与 Open-CMSIS-Pack（`.pack`）；为 `v3.1+` 国际化多语言支持预留标准翻译接口。
