# B7 L2 通用调制：完整大阶段软件验收

> B7 包含 **P0/P1/P2 整个大阶段**，基线 B6 提交 `f27331a`；
> 规范 `docs/spec/DPCK_Decisions.md` D1–D13、B0–B8 长期路线、Kconfig 唯一生成、f32 主源/f64 自动生成。
> **本页严格区分 Host 软件测试、独立代码审查、目标板动态测试；缺少后者时不得宣称 D8 全部完成。**

## 一、开发范围与兼容

B7 对原 SVPWM、Deadtime Comp、Phase Shift（SPS）、Phase Shift EPS、PFM、Interleave、Burst **七个模块扩充加固**，维持既有快环语义、结构体 ABI 及 SVPWM/Deadtime 的 CLA 兼容性（并修复原 `dpc_pfm_run_f32` 对 NaN 的穿透污染）；新增 SPWM、Minpulse、DPWM、THI、Overmod、Dither **六个独立 Kconfig 模块**。合计 **13 个 B7 软件组件**；全局 L1 23 + L2 56 = **79 个**通用可单独选择模块。三电平 SVPWM 本轮按路线图继续暂缓，不新增平台或 L3 功率拓扑。

完整数学模型、线电压守恒、Holtz 双模过调制 17 点查表反演、计算预算和硬件边界见 [B7 通用调制设计](../algorithms/L2/pe/b7.md)。调制层仅生成归一化占空比、开关周期起点、频率指令和软件门控许可；死区插入、桥臂互补防直通、多相周期同步重载、自举电容刷新保证以及硬件 Trip Zone/Break 均由 BSP 与功率级硬件独立承担。

## 二、可复验软件验收命令

```sh
python -B tools/ci/check_tree.py
python -B tools/ci/check_code_style.py --check
python -B tools/codegen/gen_precision.py --check
python -B tools/dpck_tools/ref/L2/pe/b7.py --check
python -B tools/ci/check_development_plan.py
python -B -m unittest discover -s tools/ci -p "test_*.py"
python -B tools/ci/check_b7_matrix.py --generator "MinGW Makefiles"
python -B tools/ci/check_b7_longrun.py --generator "MinGW Makefiles"
python -B tools/ci/check_module_matrix.py
python -B tools/ci/check_module_matrix.py --build --generator "MinGW Makefiles" --module MOD_SVPWM --module MOD_DEADTIME_COMP --module MOD_PHASE_SHIFT --module MOD_PHASE_SHIFT_EPS --module MOD_PFM --module MOD_INTERLEAVE --module MOD_BURST --module MOD_SPWM --module MOD_MINPULSE --module MOD_DPWM --module MOD_THI --module MOD_OVERMOD --module MOD_DITHER
python -B tools/ci/check_configs.py --generator "MinGW Makefiles"
python -B tools/ci/check_export.py --compile --compiler gcc
python -B tools/ci/check_b7_export.py --compiler gcc
python -B tools/ci/check_b7_integrated.py --generator "MinGW Makefiles" --coverage
git diff --check
```

四精度矩阵在未启用 M1/M2/M3 或任意 APP 前提下单独选择全部 B7 `MOD_*`（含其 Kconfig 依赖）；整体集成矩阵同时选中 B2/B3/B4/B5/B6/B7 和历史 M3，运行所有 CTest、Gcov。受影响 13 个 `dpc_*_f32.c`（及内联头）覆盖率独立列示并强制门禁，避免其他模块掩盖缺口。

## 三、实际验收（逐项填写，勿推测）

| 检验类别 | 实测结果 |
|---|---|
| Python 黄金向量及 f32/f64 实际单元 | **通过**：12 角度 SVPWM（七段/五段/六扇区）/SPWM/DPWM(0..3/MIN/MAX)/THI 黄金向量与线电压守恒、单相双极性/单极性 SPWM、Minpulse clamp/snap、Holtz 过调制 8 工况黄金向量及 72 点整周期傅里叶基波检验（误差 < 0.3%）、PFM/Burst/Interleave/SPS/EPS/Dither 逐字段非法参数与 NaN/Inf 防护 |
| B7 独立 libm/poly × f32/f64 | **4/4 PASS**，四组独立配置全部通过编译与浮点陷阱下的 CTest |
| M0–M3/B2–B7 全量 CTest | **98/98 PASS**：按完整 M3 + B2–B7 + f64 配置重新编译并通过全部 98 项主机 CTest（含 C++ 公开头检查与全部 M1–M3 SIL 闭环） |
| 100,000,000 拍长期数值有界性 | **PASS**：PFM、Burst、Dither 三角波（整数相位 10⁸ 拍精确归零无漂移）与 PRBS（xorshift32 恒非零） |
| f32-only / f64-enabled 软件导出 | **PASS**：B7 全选模块及通用 `host_test`/`host_m3` 导出包在独立 C99 严格编译（`-pedantic-errors -Werror`）下链接运行通过 |
| 79 模块清单校验与 B7 13 模块独立裁剪构建 | **79/79 配置清单 PASS**；**B7 13/13 独立裁剪严格 C99 + C++ 公开头构建及烟测 PASS** |
| Kconfig allnoconfig/allyesconfig/随机配置及非法配置 | **PASS**：配置 round-trip、非法配置拒绝、Host 随机/边界配置实际构建及单头 C/C++ 自包含检查通过 |
| Host 软件 D8 L0–L2 覆盖率 | **PASS**：行 3962/3973（99.72%）、分支 3443/3569（96.47%），超过 D8 ≥95%/≥90% |
| B7 13 个组件逐项覆盖率 | **PASS**：行 817/818（99.88%）、分支 629/631（99.68%）；13/13 个模块均独立达到行 ≥95%、分支 ≥90%，由 `check_coverage.py --b7-details` **强制失败门槛**。逐项数据见下表 |
| Host GCC/Clang、ASan/UBSan、浮点陷阱 | **已通过本机 MinGW GCC 8.1.0 严格 C99、`-Werror`、浮点陷阱与 C++ 头检查**；本机未安装 clang/ASan/UBSan/MSVC 可执行文件，未宣称跨编译器与 sanitizer 本地通过 |
| CI GCC13/Clang18/MSVC | **B7 CI 规则已接入 `.github/workflows/m0.yml` 并已核对**；远端 GCC13/Clang18/MSVC 工作流尚未在远端运行，不能冒称通过 |
| Zynq-7000、F28377S/CLA 编译、实板 WCET、功率级死区/开关实验 | **未取得当前版本硬件取证**（用户当前无板卡，留待 B8 交叉编译/QEMU 及后续有板实测） |
| cppcheck、clang-tidy、GCC analyzer、MISRA、人工审查与偏离登记 | **未形成全部外部验证及人工签字**；本机未安装 cppcheck/clang-tidy，留待 B8 统一收口 |

**B7 主机软件验收已通过**：全部 13 个调制组件的算法功能、既有接口与 CLA 兼容、NaN/Inf 故障安全、1 亿拍长跑、独立裁剪、精度矩阵、导出链接以及整库/逐组件覆盖率门槛均已满足。**D8 全工具链、静态分析/人工复核和目标板硬件取证尚未关闭**，不得沿用历史硬件数据替代本版验证。

### B7 每组件独立 f32 代码覆盖率（GCC gcov）

统计严格针对 13 个 `L2/pe/modulation/dpc_*_f32.{c,h}` 组件，`tools/ci/check_coverage.py --b7-details` 对任一组件行低于 95% 或分支低于 90% **立即报错**，不以其他模块高覆盖率抵消。

| 组件 | 行覆盖率 | 分支覆盖率 |
|---|---:|---:|
| SVPWM | 162/162（100.00%） | 59/59（100.00%） |
| Deadtime Comp | 59/59（100.00%） | 58/58（100.00%） |
| Phase Shift (SPS) | 16/16（100.00%） | 10/10（100.00%） |
| Phase Shift EPS | 29/29（100.00%） | 22/22（100.00%） |
| PFM | 57/57（100.00%） | 66/66（100.00%） |
| Interleave | 55/55（100.00%） | 50/50（100.00%） |
| Burst | 57/57（100.00%） | 54/54（100.00%） |
| SPWM | 54/54（100.00%） | 58/58（100.00%） |
| Minpulse | 60/60（100.00%） | 44/44（100.00%） |
| DPWM | 67/67（100.00%） | 44/44（100.00%） |
| THI | 45/45（100.00%） | 50/50（100.00%） |
| Overmod | 87/88（98.86%） | 48/50（96.00%） |
| Dither | 69/69（100.00%） | 66/66（100.00%） |
| **B7 合计** | **817/818（99.88%）** | **629/631（99.68%）** |

## 四、固定风险和交接

1. `Overmod`（含 `hypot`/`atan2`/`cos`）与 `THI(angle)`（含 `sincos`）为 CPU 路径组件，不可假设在 C28x CLA 高速 ISR 中零成本运行；`SVPWM` 与 `Deadtime Comp` 原内联函数维持 CLA 可用。
2. `DPWM` 与 `Minpulse(SNAP)` 会使某桥臂连续钳位于 0% 或 100%，自举电容驱动电路必须由硬件/BSP 评估最大连续导通时间限制。
3. `PFM` 与 `Dither` 仅输出软件频率命令，开关周期切换的无毛刺同步重载、LLC 容性区/ZVS 保护与谐振腔软启动均属 L3/BSP 职责。
4. `Phase Shift`（SPS/EPS）与 `Interleave` 切相均要求硬件定时器原子同步更新，防止相位跳变引入直流偏磁或短脉冲直通。
5. 下一完整阶段为 **B8 全量回归与阶段验收**（优先推进无板可闭环的交叉编译、QEMU、静态分析与多工具链清零）。
