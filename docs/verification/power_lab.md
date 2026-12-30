# Virtual Power Lab

Use a host C compiler, CMake 3.20+ and Python 3.10+ to run the DPCK control loops without a board.
The Buck lab includes sampled-data stability checks and multi-objective tuning. The other three
labs close the loop around the existing C applications and tune one PI at a time.
All models, searches and report generation run on the host.

## Quick start

Install the [lab dependencies](design_and_bindings.md#run-on-a-pc). In the repository root set
`$env:PYTHONPATH="tools"` in PowerShell or `export PYTHONPATH=tools` in Bash.
Each command needs a new output directory.

```sh
python -m pip install -r tools/requirements-lab.txt
python -m dpck_tools.lab --robust --out build/buck-balanced
python -m dpck_tools.lab --robust --peak-weight 8 --out build/buck-peak
python -m dpck_tools.lab.power boost --out build/boost
python -m dpck_tools.lab.power bidir --out build/bidir
python -m dpck_tools.lab.power llc --out build/llc
```

Open `DPCK_Studio.bat` or `python -m dpck_tools.studio`. Select **Buck 实验室 → 多目标整定**
for stability analysis or **多拓扑实验室** for Boost, bidirectional and half-bridge LLC.
The waveform tab shows nominal and worst tracking cases. Save results to inspect individual
corners, reproduce the settings or review the exported C configuration. Changing an input
invalidates the previous result. A rejected search returns 2 and saves diagnostics without a header.

## Buck 多目标整定

先完成[参考阶跃和扰动测试](design_and_bindings.md#buck-transients)。
`--robust` 自动启用扰动测试，同时为每套通过阶跃筛选的系数检查频域约束。
原有 `--stress` 和普通阶跃模式保留各自的目标与输出格式。

1. 在主界面选择电路参数、交越频率上限、标称相位裕度目标和阶跃约束。
2. 点击“多目标整定”，设置非理想参数及裕度下限。在“负载与扰动”页设置电导、母线跌落、延迟和容差范围。
3. 点击“多目标整定”搜索，或用“仅复核指定点”检查给定频率和相位。
4. 打开“波特图与裕度”。图中第一条线是标称元件、零附加延迟的环路。其余线来自最差增益裕度、相位裕度、延迟裕度和灵敏度峰值的工况，重复项只显示一次。工况编号可关联“容差明细”。在“合格方案”中对照各项代价和 Pareto 标记。

![Buck multi-corner Bode magnitude in DPCK Studio](../assets/studio-bode.png)

### 非理想功率级

| 选项 | 默认值 | 模型与范围 |
|---|---:|---|
| `--esr-mohm` | 15 | 电容串联电阻，0–1000 mΩ。负载切换时电容内部电压连续，端口电压可跳变。 |
| `--dead-ns` | 50 | 每周期开通时间损失，最多为标称周期的 10%。假设电感正电流，开启死区模型后电流到零或反向会停止该工况。 |
| `--pwm-bits` | 12 | 占空比按最近码量化，再减去死区占比。支持 4–20 位，0 关闭量化。 |
| `--jitter-pct` | 2 | 采样点按独立的固定种子序列准时或推迟指定百分比，允许 0–25%。相邻间隔可为短、标准、长三种，区段边界与标称时间对齐。 |

设内电容电压为 Vc、电感电流为 i、负载为 R、电容 ESR 为 r。端口电压为
`V = R (Vc + r i) / (R + r)`，状态方程为 `L di/dt = Vin d − DCR i − V` 和 `C dVc/dt = i − V/R`。
预先计算各时间间隔的零阶保持矩阵。小数拍 PWM 延迟按实际间隔的比例分段积分。
控制器沿用标称周期下的单精度系数，每拍只调用一次。抖动表示采样与控制更新时刻一起变化，
死区折算按标称周期固定。启用 ESR 时峰值检查包含负载切换瞬间的端口跳变。

### 频域与权重

在联合测试的每个器件组合、PWM 延迟和负载状态下，使用实际单精度系数和 ESR 建立固定时钟的线性环路。
其中 F 为状态转移矩阵，H 为端口测量行向量，m 为整数拍延迟。旧命令和新命令作用的矩阵分别为 Go 和 Gn。
从占空比命令到采样电压的传递函数为 `H (zI − F)⁻¹ (Gn + Go/z) z⁻ᵐ`。
把它与补偿器相乘得到开环响应 L。ADC、PWM 量化、死区、抖动和限幅的影响在时域单独检查。

- 从采样频率的百万分之一到 Nyquist 频率取 1,537 个对数频点，对检测到的交点二分细化，并在局部峰值附近加密搜索。极窄的未采样峰与相切交点仍可能漏检。
- `--min-gm-db 6` 取负实轴交点中最小增益裕度，包含 Nyquist 端点。无此交点时记为空。
- `--min-pm-deg 30` 取所有单位增益交点最小有符号相位裕度。没有交点则拒绝。
- `--min-delay 1` 对各交点求相位裕度除以每拍相移角，取最小值。它估计额外纯延迟的余量，单位为拍。
- `--max-ms 2.5` 限制灵敏度峰值 Ms，即 `max |1 / (1 + L)|`。这里 Ms 无量纲。

满足硬约束后再做 Pareto 筛选。当另一方案的四项代价都不高、且至少一项更低时，当前方案不进入前沿。
默认各权重为 1，按加权平均代价从小到大排序。权重必须非负且至少一项为正。更改权重不会放宽硬约束。

| 选项 | 代价 |
|---|---|
| `--peak-weight` | 最坏扰动偏差 / 偏差上限 |
| `--time-weight` | 扰动恢复、阶跃收敛分别除以各自上限后取平均 |
| `--step-weight` | 最坏参考阶跃超调 / 超调上限 |
| `--margin-weight` | 6 / GM、45 / PM、1 / 延迟裕度及 Ms / 2 的平均。无增益交点贡献的 GM 代价为 0。 |

默认 48 V → 12 V、100 kHz 示例从 96 套候选中选出 9 套做扰动与频域测试，4 套通过全部约束。以下为仿真记录，最坏值可来自不同工况。

| 设置 | 标称设计 | 最大扰动偏差 | 最慢恢复 | 0.1 V 阶跃超调 | 最小 GM | 最小 PM | 额外延迟裕度 | Ms |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| 等权 | 1 kHz / 80° | 14.72% | 1.280 ms | 15.86 mV | 15.63 dB | 67.57° | 16.96 拍 | 1.72 |
| 偏差权重 8 | 2.5 kHz / 80° | 9.79% | 1.500 ms | 27.78 mV | 8.71 dB | 31.85° | 3.73 拍 | 1.92 |

[![相同器件参数下两种整定方案对输入跌落与负载突变的响应](../assets/buck-comparison.svg)](../assets/buck-comparison.svg)

图中两次仿真均取输出偏差最大的联合扰动工况。左右图分别以 10 ms 和 20 ms 为零点。运行本页开头的两条 Buck 命令后，可以用各自的 `report.json` 和 `stress-combined.csv` 重新绘图。

```sh
python tools/docs/plot_buck_readme.py build/buck-balanced build/buck-peak --out build/buck-comparison.svg
```

`report.json` 使用 schema 3。新增 `margins.csv`、`bode.csv` 和 `tradeoffs.csv` 分别记录线性化指标、图中曲线和合格方案。
`stress-*.csv` 另记实际采样时间、时钟偏移、量化与死区后的 PWM 命令和内部电容电压。
导出的 `buck_lab.h` 仍为[标称偏置与增量占空比控制器](design_and_bindings.md#buck-lab)。

## 多拓扑实验室

![Studio half-bridge LLC simulation and PI tuning](../assets/studio-llc.png)

三个实验均编译并调用库中的单精度快环，采用双精度功率级。一次试验从 0 到 150 ms，每 50 ms 切换一次。
默认在第二段将输入降低 5%，第三段恢复。Boost 和 LLC 同时增加 25% 电导，双向实验改为反向电流指令。
`--sag-pct`、`--load-pct`、`--tol-pct` 和 `--limit-pct` 可调整范围，双向实验无需电导参数。
`--check` 只复核输入的 `--kp`、`--ki`。自动整定将 Kp、Ki 各乘以 0.7、1 或 1.3，跳过超过接口范围的候选。
每套增益取两个器件参数的标称值与正负容差，去掉重复值。默认每种拓扑共 81 个工况。

| 模式 | 快环与默认工作点 | 功率级和扫参 |
|---|---|---|
| `boost` | `dpc_boost_fast_step_f32`，50 kHz，24 V → 48 V，12 Ω。整定电压外环，电流内环固定 Kp 0.04、Ki 120。 | 同步升压连续电流平均模型，电感 330 µH、电容 470 µF 各 ±10%，DCR 60 mΩ。初始为带损耗平衡点。每个占空比保持周期用四个四阶 Runge–Kutta 子步。 |
| `bidir` | `dpc_bidir_dcdc_fast_step_f32`，20 kHz，400 V ↔ 48 V。整定电流环，+10 A → −10 A → +10 A。 | 双端恒压源，中点电压为高侧占空比乘高压端电压。分段解析积分电感电流，400 µH 和 60 mΩ 各 ±10%。低压端正电流代表充电。 |
| `llc` | `dpc_llc_fast_step_f32`，20 kHz 控制，90–150 kHz 调频，400 V → 48 V，6 Ω。整定调频电压环。 | 半桥基波近似。Lr 40 µH、Cr 63 nF 各 ±5%，Lm 160 µH，匝比 4，串联损耗 0.1 Ω，输出包络时间常数 0.4 ms。 |

LLC 的等效负载和激励采用 [TI SLUP263 的基波模型，第 7–8 页](https://e2e.ti.com/cfs-file/__key/communityserver-discussions-components-files/196/6014.slup263.pdf#page=7)。
一次侧交流等效电阻为 `8 n² R / π²`。令它与励磁电感并联得到 Zp，再与串联谐振支路和损耗组成总阻抗 Z。
输出包络跟踪 `Vin |Zp/Z| / (2n)`。一阶时间常数由用户指定，用于比较控制器。该近似适用于谐振附近的初步筛选，
不计算逐开关波形、磁饱和、整流换流或 ZVS。若总阻抗进入容性区则停止试验。

### 验收与复现

每一段的最后 10% 必须保持在目标 ±1% 内。峰值、平均绝对跟踪误差在后两段统计。
双向实验按电流斜坡参考计算跟踪偏差，按最终指令计算恢复时间。调频实验允许初始预热期间从最高频率启动。
保护触发、模型越界、执行端限幅、未收敛或峰值超过上限均淘汰。
各方案对所有工况取最坏指标，再比较 `(峰值偏差 + 平均绝对误差) / 偏差上限 + 恢复时间 / 50 ms`。

| 默认仿真 | 推荐 Kp / Ki | 初始 → 推荐最坏跟踪偏差 | 初始 → 推荐最慢恢复 |
|---|---|---:|---:|
| Boost | 0.78 / 156 | 4.83% → 4.10% | 14.92 → 12.32 ms |
| 双向 | 1.95 / 1560 | 3.65% → 2.95% | 12.20 → 11.85 ms |
| LLC | 3250 / 780000 | 3.59% → 3.13% | 16.80 → 12.85 ms |

`report.json` 和 `cases.csv` 保存输入、各 PI 候选和失败原因。合格方案另有 `nominal.csv`、`peak.csv` 和 `power_pi.h`。
`command` 在 LLC 中表示频率 Hz，其余为占空比。`current_a` 在 LLC 中为基波电流峰值估计。
头文件只含所整定环路的 PI 配置，集成时仍须复核实际采样周期、反馈比例、保护和各级限幅。

```sh
python tools/ci/check_buck_lab.py
python tools/ci/check_buck_stress.py
python tools/ci/check_power_lab.py
```

最后一项校验使用独立状态转移和复阻抗计算核对导出的波形与频域结果。Windows CI 增加 `--studio` 验证界面。
这些测试无法给出目标板中断周期、开关损耗、EMI 或实际硬件稳定性的结论。
