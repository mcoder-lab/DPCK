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
