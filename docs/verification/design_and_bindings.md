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
