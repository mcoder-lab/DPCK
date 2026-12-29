# 离线补偿器设计工具链与 Python `ctypes` 联合仿真指南

## 1. 离线补偿器综合工具（`tools/dpck_tools/design`）

无需安装 SciPy，纯 Python 3.10+ 实现，支持预畸变双线性（Pre-warped Tustin）精确离散化并一键输出符合 DPCK 编码规范的 C99 `static const` 配置结构体：

- `design_pi_rl`：一阶 RL 对象零极点对消电流环 PI 综合（`dpc_pi_cfg_f32_t`）
- `design_type2_2p2z`：Venable K-factor Type II 补偿器综合（`dpc_2p2z_cfg_f32_t`，穿越点幅频/相频精确对齐）
- `design_type3_3p3z`：Venable K-factor Type III 补偿器综合（`dpc_3p3z_cfg_f32_t`，支持高达 170° 相位提升）
- `design_pr` / `design_notch`：准 PR 与二阶陷波器参数构造
- `format_c_struct`：输出可直接粘贴至 C 源码的配置结构体

命令行示例：

```sh
PYTHONPATH=tools python -m dpck_tools.design --kind 2p2z --name buck_vloop --fs 100000 --fc 400 --boost 60 --gain-db -33.6
```

## 2. Python `ctypes` 实时 C 算法联合仿真（`bindings/python`）

`bindings/python/dpck_ctypes.py` 直接调用 Kconfig 清单，将 DPCK 真实 C 源码与 `bindings/python/dpc_py_shim.c` 编译为本地动态库（Windows `.dll` / Linux `.so`），通过 `ctypes` 在 Python 中直接驱动真实 C 控制律（如 `dpc_buck_fast_step_f32`、`dpc_overmod_run_f32`、`dpc_svpwm_run_checked_f32` 与 `dpc_scope_f32` 环形触发录波器）完成闭环验证：

```sh
python -B -m unittest discover -s tools/ci -p "test_design_and_bindings.py"
```

## Buck FRA

### Reproduce the offline check

Build and run the [host Buck example](https://github.com/mcoder-lab/DPCK/tree/develop/examples/host_buck_sim)
using the quick-start build directory `build/try-buck`. Set `$env:PYTHONPATH = "tools"` in PowerShell
or `export PYTHONPATH=tools` in Bash. Run from the repository root.

```sh
python -m dpck_tools.debug fra build/try-buck/buck_fra.dpck --response plant --out-html build/try-buck/plant.html
python -m dpck_tools.debug fra build/try-buck/buck_fra.dpck --design-type type2 --fs 100000 --fc 2000 --pm 55 --out-html build/try-buck/type2.html --out-json build/try-buck/type2.json
python tools/ci/check_buck_fra.py build/try-buck/buck_fra.dpck build/try-buck/type2.json
```

The design goal is a local constraint. All three gain crossings below belong to **one** predicted loop.
The delay column holds the controller fixed and subtracts 360° × frequency / sample rate.

| Crossing | Direction | Phase margin | With one extra sample | Independent frequency |
|---:|---|---:|---:|---:|
| 983.45 Hz | Falling | 86.64° | 83.10° | 982.48 Hz |
| 2,000.00 Hz | Rising | 55.00° | 47.80° | 2,000.01 Hz |
| 2,428.19 Hz | Falling | 11.26° | 2.52° | 2,429.81 Hz |

For comparison, repeat the design command with `--design-type type3 --fc 4000` and different
output paths. The same modeled plant gives one visible crossing near 4 kHz, with 55° of phase
reserve or 40.6° after one extra sample. This exercise changes both controller order and target
frequency. Neither design is a hardware recommendation. The measured band is 200–6250 Hz.

### 数据含义与适用范围

- `--response plant` 只绘制功率级响应。输入已经是负反馈环路增益时用 `--response loop`。未指定类型且不做综合时，沿用环路增益假设。二进制帧本身没有记录激励位置。
- `--design-type` 使用功率级数据。扫频输入可以是 `.dpck` 或三列 CSV（`freq_hz,mag_db,phase_deg`）。工具按频率排序，展开相位，在对数频率轴上对 dB 和角度插值。相邻点间实际相位变化应小于 180°。重复频率、频带外目标或不可实现的相位提升会报错。
- 工具把控制器系数量化到 binary32，再用双精度计算频响，并与功率级相乘。JSON 中的 `target` 表示设计点，`crossings` 列出采样点和相邻点连线上的全部 0 dB 交点。`analyze_bode` 保留首个交点摘要。增益裕度取首次负实轴交点，频带内未找到时显示 N/A。
- C 示例的录波来自原电流模式双环。设计报告单独预测电压补偿器与功率级的组合，未把生成的系数写入该双环。预测未模拟逐拍舍入、限幅、ADC 噪声和具体 PWM 时序。稀疏扫频可能漏掉额外交点，仅凭这些数值不能判定闭环稳定性。

### 独立参考

模型使用 48 V 母线、47 µH、100 µF、0.15 Ω 电感串联电阻、2 Ω 负载和 100 kHz 采样率。
激励为占空比扰动。C 示例在每次前向欧拉更新**之后**记录电压。设 `a = Ts/L`、`b = Ts/C`、`z = exp(j·2πf·Ts)`，
则对应的离散模型为 `G(z) = 48·a·b·z / ((z−1+0.15a)(z−1+b/2)+a·b)`。
若改为更新前读数，需多计一拍延迟。实际工程还需核对采样与执行时刻，避免重复计入延迟。

CI 的 `check_buck_fra.py` 按这个离散方程逐点检查幅相，再用多项式直接求值，在 6,051 个整数频率处检测交点并二分细化。
示例验收要求幅值误差不超过 0.005 dB，相位误差不超过 0.01°，交点数量和方向一致，穿越频率偏差不超过 5 Hz，
相位裕度偏差不超过 0.5°。这些门槛只针对本示例。该参考验证软件模型中的扫频与插值，不能量化真实电路与模型之间的差异。

## Buck Lab

### Run on a PC

Use a source checkout, Python 3.10+, CMake 3.20+ and a native C compiler. Install the optional
lab requirements. Set `$env:PYTHONPATH = "tools"` in PowerShell or `export PYTHONPATH=tools` in Bash.
Run from the root of the repository. Output directories must be new.

```sh
python -m pip install -r tools/requirements-lab.txt
python -m dpck_tools.lab --out build/buck-tuned
python -m dpck_tools.lab --mode check --fc 500 --pm 70 --out build/buck-check
python -m dpck_tools.lab --mode reference --out build/buck-reference
```

Open **Buck 实验室** with `python -m dpck_tools.studio` or `DPCK_Studio.bat`. The lab builds a temporary
host executable with the actual DPCK single-precision 2P2Z and 3P3Z routines. It does not modify
the selected project. With a non-default host toolchain, pass e.g. `--generator Ninja` to the CLI.
Install Tk for the GUI. A cross compiler alone cannot run these host tests.

![Buck Lab with nominal and peak overshoot responses](../assets/studio-buck-lab.png)

| Command | Studio | Meaning |
|---|---|---|
| `--mode tune` (default) | 自动整定 | Search a finite grid. The frequency is a ceiling and the phase margin is a nominal design goal lower bound. |
| `--mode check` | 指定点复核 | Test only the specified frequency and phase target with all three design methods. |
| `--mode reference` | 复现固定基准 | Replay the frozen 48 V case from the [Buck sweep](#buck-fra), including known failures. No recommendation. |

The default 48 V to 12 V simulation uses a +0.1 V reference step at 100 kHz. A typical result is a
model-matched 2P2Z near 500 Hz and 70° with 1.07 ms worst settling and 5.36% worst overshoot
relative to the step. The two worst metrics can come from different cases. The plotted traces
compare nominal operation with the case of largest overshoot. They show the voltage loop around
a DC bias, independent of the current-mode dual loop in the host example.

### 参数与工况

输入框对应命令行的 `--vin`、`--vout`、`--load`、`--step`、`--l-uh`、`--c-uf`、`--dcr`、`--fs`、
`--fc`、`--pm`、`--overshoot` 和 `--settle-ms`。电压用 V，负载与电感直流电阻用 Ω，电感、电容用 µH、µF，
频率用 Hz，相位用度，超调用阶跃幅度的百分比。默认最大超调 30%，收敛时间上限 10 ms。输入电压按标称的
5/6、1、7/6，负载电阻按 0.75、1、1.5，L 和 C 分别按 0.8、1、1.2 取值。每个模型共有 81 组工况。

采样率取 10–500 kHz，指定频率在采样率的 0.1%–20% 之间。仅模拟正向小阶跃。若低输入、重载时已经没有
占空比余量，或前向欧拉离散化导致开环功率级发散，工具会拒绝该组参数。可提高采样率并核对单位。
例如，运行另一组参数可用以下命令。

```sh
python -m dpck_tools.lab --vin 24 --vout 5 --fs 80000 --out build/buck-24v
```

### 设计与验收

1. **生成候选。** 自动模式从交越频率上限的 1/8 到上限，等步长取 8 个频率。在给定标称相位目标基础上增加
   0°、10°、15°、25°，额外目标最多取 85°，去重并丢弃低于原目标的值。逐一尝试模型匹配 2P2Z、
   K 系数 Type II、Type III。默认共 96 组。搜索只比较这些候选，可能没有可行解。
2. **检查量化。** 标称设计用零阶保持（ZOH）和一拍延迟。模型匹配法用标称功率级的两个离散极点设置控制器零点，
   分母含积分极点与一个介于 0 和 1 之间的实极点，按设计点的幅相解出增益与实极点。控制器系数先量化到 binary32。
   在 768 个对数频点和设计点复查环路，仅保留检测到一次下降穿越的方案。再用二分法核对频率和相位，
   标称误差限分别为 0.1% 和 0.05°。这是标称点指标，无法排除频率网格之间的遗漏。
3. **保留完整状态。** 使用电感电流、电容电压、补偿器记忆值和必要的延迟状态计算闭环极点，避免标称零极点
   对消隐藏物理模态。在前向欧拉和 ZOH 两个平均模型上分别扫描 1 拍和 2 拍延迟。1 拍使用本次更新前的电压，
   2 拍使用上次读数。任一极点模值达到 `1 − 1e-8` 即淘汰。固定基准额外检查 0 拍数学对照。
4. **执行真实 C 代码。** 对极点检查合格的每套系数执行 324 次阶跃。每拍调用一次 DPCK 单精度补偿器，
   功率级用双精度更新。每组从平衡点开始，观测 100 ms，最后 10 ms 必须连续处于阶跃幅度的 ±2% 内。
   偏离起点达到 10 倍阶跃幅度会提前停止。限幅、提前停止、未收敛或超过任一指标上限均淘汰。
5. **排序。** 先比较最慢收敛时间，再比较最大超调、控制器阶数，最后按生成顺序打破平局。
   没有合格方案时保留诊断，命令行返回 2，不生成推荐头文件。输入错误或运行环境异常也会返回非零状态。

### 保存与复现

点击“保存结果”会在所选目录里新建一个带时间戳的子目录。输入改变后需重新计算。

- `report.json` 保存输入、候选、淘汰原因、推荐编号和最大超调工况。`designs[].controller` 中的限幅是绝对占空比范围。
- `cases.csv` 按设计编号关联工况与极点。有 C 阶跃时记录停止拍数、限幅次数、峰值电流增量、超调百分比、收敛时间和末段误差。
  不可用指标记为 −1。极点检查前被淘汰的方案没有工况行。整次运行无记录时不写这个文件。
- 合格方案另存 `step.csv` 和 `buck_lab.h`。前者含标称与最大超调工况的完整时序。后者对应
  `nominal_delta`，导出的是**增量占空比**控制器。用电压误差作为输入，将输出加上 `buck_duty_bias`。
  每个工况的平衡占空比为 `Vout × (1 + DCR / R) / Vin`，限幅平移至 `[−bias, 0.95−bias]`。
  头文件仅使用标称偏置。改变工作点时需同步重算偏置与限幅，不能把增量直接当作 PWM 占空比。

在主机上运行 `python tools/ci/check_buck_lab.py` 可执行 CI 同款校验。固定基准使用历史 C 扫频的两个实测仿真点，
重建三套原始设计，核对 1,458 条极点记录和 972 条 C 阶跃记录。独立特征多项式与状态矩阵的最大极点模值偏差
需小于 1e-8，同时保留两个极点在单位圆内却收敛过慢的反例。CI 还会检查默认推荐的 324 个工况及波形。

**适用范围。** 实验室使用线性平均模型和固定采样延迟。模型未覆盖开关纹波、死区、ADC 量化、ISR 抖动和硬件保护。
这些结果只用于离线筛选。交叉编译不能证明目标板执行时间或实物闭环性能。
