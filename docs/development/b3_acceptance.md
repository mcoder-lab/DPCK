# B3 L1/DSP 完整阶段验收记录

> 当前批次：完整 B3（不拆分交付） · 基线 B2 `fe0a01b` · 日期：2026-11-20。
> 严格执行 B0–B8 路线与 D1–D13 决策。当前为软件实现与主机证据，不能替代真实目标板安全、WCET 或人工代码评审。

## 1. B3 一次性交付范围

B3 规划的 13 个 L1/DSP 模块全部包括：原有的 LPF1、Biquad、Transform 三项向后兼容扩展；新增 HPF1、MAVG、Integrator、Median、Diff、Goertzel、Symcomp、FIR、SDFT、Kalman1 十项。P0/P1/P2 均在**一个阶段**完成，不把 P2 推迟交付。

- [x] LPF1 保留原后向欧拉，新增独立 Tustin 实例和状态复位；Biquad 保留 DF2T，增加 DF1、最多 4 节级联、RBJ 低通设计和 reset 式换系数；Transform 补两相/旋转而不改原三相 Clarke/Park。
- [x] MAVG/Median/FIR 所有数组固定大小，MAVG 快路径 O(1) 并提供慢路径重基准；Goertzel/SDFT 的负指数及最新样本相位零约定统一。
- [x] Integrator Euler/Tustin、饱和/一次区间回绕，Diff 滤波微分；Symcomp 纯数学三相复数；Kalman1 标量 CPU 估计器。
- [x] 对全部新增 API 记录 Doxygen 数值范围、异常状态、运行复杂度、历史状态和窗口重置语义：[完整 B3 算法设计](../algorithms/L1/dsp/b3.md)。
- [x] 每项使用独立 Kconfig `MOD_*`，保持 f32 手写、f64 自动生成与 `include/L1`、`src/L1` 目录规范。
- [x] 开发范围不含新平台、Zynq/C28x 移植后端扩展、不迁移 L2 Notch 或引入新 L3 功率拓扑。

B3 完成后 L1 有 23 个模块（B2 math 10 + B3 dsp 13），L2 保持 26 个模块，总共 **49 个 L1/L2 模块**。Q15/Q31 Fixed 仍按 B2 路线单独后置，**不当作 B3 未完成工作**。

## 2. 必须运行的完整软件验证

```sh
python -B tools/codegen/gen_precision.py --check
python -B tools/dpck_tools/ref/L1/dsp/b3.py --check
python -B tools/ci/check_tree.py
python -B tools/ci/check_code_style.py --check
python -B tools/ci/check_development_plan.py
python -B -m unittest discover -s tools/ci -p "test_*.py"
python -B tools/ci/check_b3_matrix.py --generator "MinGW Makefiles"
python -B tools/ci/check_b3_longrun.py --generator "MinGW Makefiles"
python -B tools/ci/check_module_matrix.py --build --generator "MinGW Makefiles"
python -B tools/ci/check_configs.py --generator "MinGW Makefiles"
python -B tools/ci/check_export.py --compile --compiler gcc
python -B tools/ci/check_b3_integrated.py --generator "MinGW Makefiles" --coverage
```

其中 B3 独立矩阵覆盖 **libm/poly × f32-only/f64-on**，所有 13 个 B3 DSP 模块启用、M1/M2/M3 关闭。M3 集成矩阵同时启用全部 B2 数学及 B3 DSP，允许用单一 CTest 覆盖旧 M0–M3 闭环和新 DSP 黄金向量。主机使用 MinGW GCC、`-Werror`、Debug 浮点异常陷阱、gcov；不同 CPU/编译器须另行取证。

## 3. 验收结果

| 验收项 | 结果 | 证据或边界 |
|---|---|---|
| B3 数值参考与 f32/f64 生成 | **通过** | Python 独立直接 DFT / 递推黄金向量、`gen_precision.py --check` |
| 4 个精度/后端独立 DSP 配置 | **4/4 通过** | B3 全部 13 模块，Debug 浮点陷阱、Unity、各模块烟测 |
| B3 MAVG 漂移长跑 | **1e8 步通过** | Release 100,000,000 次滑窗更新；每 4096 步调用一次显式 rebase |
| 49 个 L1/L2 模块单独裁剪/构建/烟测 | **49/49 通过** | `check_module_matrix.py --build --generator "MinGW Makefiles"`：各自生成配置、编译、链接 C++ 公开头并运行对应烟测 |
| M0–M3 联合 B2/B3 回归 | **64/64 通过** | Host M3 + 全 B2/全 B3 的原有闭环和新增 DSP 测试 |
| L0–L2 行/分支覆盖率 | **通过 D8 门槛** | gcov 行 **1579/1599=98.75%**（≥95%）；分支 **1311/1418=92.45%**（≥90%）；包含 B3 Unity 与原 M0–M3 测试 |
| L3 兼容覆盖率 | **达到行门槛** | 行 1302/1377=94.55%，分支 1328/1787=74.31%；不误报 L3 分支已达 90% |
| Kconfig 配置往返/随机实际构建 | **通过** | `check_configs.py --generator "MinGW Makefiles"`：defconfig 往返、非法配置拒绝、allnoconfig、allyesconfig、四组随机配置实际构建/测试 |
| C/C++ 严格警告、代码规范 | **本机通过** | MinGW GCC 8.1、C99/C++ 公开头编译、`-Werror`、浮点陷阱、294 个源码文件风格与 f64 镜像一致性检查 |
| f32/f64 对外导出包独立编译链接 | **通过** | `check_export.py --compile --compiler gcc`，两种精度消费者仅使用打包内文件 |
| 远端 CI 工作流 | **规则已写入** | 本机测试结果不等于 GitHub Actions 当次已执行 |
| Zynq / F28377S CLA/TMU 实板与 WCET | **本次尚未实测** | 需要周期、任务调度、定点边界、堆栈等真实证据 |
| MISRA/clang-tidy/ASan/UBSan 与人工审查 | **本次未全部执行** | 不以 Host PASS 代替各工具链及硬件验收 |

## 4. 关键风险与延后证据

1. **实时预算与周期变化**：MAVG / SDFT 重基准属于 CPU 维护任务，不能在要求严格单拍 WCET 的 ISR 里隐式执行。Goertzel 结果处理和 Kalman1 的执行开销要在实际任务周期中重新测量。
2. **数值域**：固定窗口、系数幅值和样本范围是算法合同而非建议。超出有效域的情况必须由含状态码 API 拒绝，不得通过禁用浮点异常陷阱掩盖溢出。
3. **系数替换**：Biquad set_cfg 采用显式清状态策略，可能出现输出阶跃。若 B4–B7 的控制器要求无扰切换，应使用控制层同步仲裁或另作经过黄金向量验证的双实例交叉切换。
4. **DFT 相位**：Goertzel、SDFT 返回的复数结果均以最新样本为相位零，和某些传统以窗口首样本为零的 FFT 资料不同。集成测频率响应前需对齐相位定义。
5. **外部依赖**：本次没有更换平台、不迁移现有 L2 Notch、不接触功率拓扑；历史 M3 实板测试不能当成 B3 新增 DSP 已通过物理目标板测试的证据。
