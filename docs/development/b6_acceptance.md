# B6 L2 同步、观测和辨识：完整大阶段软件验收

> B6 包含 **P0/P1/P2 整个大阶段**，基线 B5 提交 `4586f9a`；
> 规范 `docs/spec/DPCK_Decisions.md` D1–D13、B0–B8 长期路线、Kconfig 唯一生成、f32 主源/f64 自动生成。
> **本页严格区分 Host 软件测试、独立代码审查、目标板动态测试；缺少后者时不得宣称 D8 全部完成。**

## 一、开发范围与兼容

B6 对原 SRF-PLL、SOGI-PLL、ATO、SMO、Flux、FRA **六个模块扩充**，维持既有接口/结构与原快环语义；增加独立 SOGI、DSOGI-PLL、Freqmeas、DOB、DDSRF-PLL、SOGI-FLL、EKF、Luenberger 和 Relay Tune **九个 Kconfig 模块**。合计 **15 个 B6 软件组件**；全局 L1 23 + L2 50 = **73 个**通用可单独选择模块。不引入新的板级平台、功率拓扑，也不移动头文件分层。

完整模型/参数域、PLL `valid` 资格、误差范围、低速限制、计算预算和运行上下文见 [B6 数学设计](../algorithms/L2/ctrl/observer/b6.md)。Relay-feedback 仅输出有界软件请求，不直接驱动 PWM，L3/BSP 必须实现独立授权、保护及硬件 Trip Zone/Break。SOGI-FLL 的幅值资格不是相位锁定证据，EKF 专指周期角度/速度二状态，不可冒称任意电机模型 EKF。

## 二、可复验软件验收命令

```sh
python -B tools/ci/check_tree.py
python -B tools/ci/check_code_style.py --check
python -B tools/codegen/gen_precision.py --check
python -B tools/dpck_tools/ref/L2/ctrl/observer/b6.py --check
python -B tools/ci/check_development_plan.py
python -B -m unittest discover -s tools/ci -p "test_*.py"
python -B tools/ci/check_b6_matrix.py --generator "MinGW Makefiles"
python -B tools/ci/check_b6_longrun.py --generator "MinGW Makefiles"
python -B tools/ci/check_module_matrix.py --build --generator "MinGW Makefiles"
python -B tools/ci/check_configs.py --generator "MinGW Makefiles"
python -B tools/ci/check_export.py --compile --compiler gcc
python -B tools/ci/check_b6_export.py --compiler gcc
python -B tools/ci/check_b6_integrated.py --generator "MinGW Makefiles" --coverage
git diff --check
```

四精度矩阵在未启用 M1/M2/M3 或任意 APP 前提下单独选择全部 B6 `MOD_*`（含其 Kconfig 依赖）；整体集成矩阵同时选中 B2/B3/B4/B5/B6 和历史 M3，运行所有 CTest、Gcov。新/重大修改 15 个 `dpc_*_f32.c` 的覆盖率独立列示，避免其他模块掩盖缺口。

## 三、实际验收（逐项填写，勿推测）

| 检验类别 | 实测结果 |
|---|---|
| Python 黄金向量及 f32/f64 实际单元 | **通过**：独立 32 点 SOGI/DOB/Luenberger/EKF 黄金向量、f32/f64 数值对照；15 个组件逐字段非法参数/NaN/Inf/复位/失效状态；45/55 Hz FLL 和 25% 负序同步跟踪测试 |
| B6 独立 libm/poly × f32/f64 | **4/4 PASS**，全部软件模块独立配置编译和 CTest |
| M0–M3/B2–B6 全量 CTest | **91/91 PASS**：增加逐字段配置、故障注入、45/55 Hz 偏频、25% 负序工况后，按完整 M3+B2–B6 配置重新编译并运行 |
| 100,000,000 拍长期数值有界性 | **PASS**：SOGI/SOGI-FLL/DOB/Luenberger |
| f32-only / f64-enabled 软件导出 | **PASS**：B6 全选模块独立 C99 消费端严格编译、链接并运行 |
| 73 模块独立裁剪与 C++ 公开头 | **73/73 PASS**：各独立 Kconfig 模块的严格 GCC C99 构建、C++ 公开头编译链接和烟测运行；模块清单校验通过 |
| Kconfig allnoconfig/allyesconfig/随机配置及非法配置 | **PASS**：配置 round-trip、非法配置拒绝、Host 随机/边界配置实际构建及验证 |
| Host 软件 D8 L0–L2 覆盖率 | **PASS**：行 3268/3281（99.60%）、分支 2909/3056（95.19%），分别超过 D8 ≥95%/≥90% |
| B6 15 个组件逐项覆盖率 | **PASS**：行 981/984（99.70%）、分支 951/1014（93.79%）；15/15 个模块均独立达到行≥95%、分支≥90%，由 `check_coverage.py --b6-details` **强制失败门槛**（不是单纯打印）。逐项数据见下表 |
| Host GCC/Clang、ASan/UBSan、浮点陷阱 | **已通过本机 MinGW GCC 8.1.0 严格 C99、`-Werror`、浮点陷阱与 C++ 头检查**；本机无 clang/ASan/UBSan/MSVC 可执行文件，未宣称跨编译器与 sanitizer 通过 |
| CI GCC13/Clang18/MSVC | **B6 CI 规则已接入、YAML 可解析且 B6 检查步骤已核对**；远端 GCC13/Clang18/MSVC 工作流未执行，不能冒称通过 |
| Zynq-7000、F28377S/CLA 编译、实板 WCET、相序/噪声/启动实验 | **未取得当前版本硬件取证** |
| cppcheck、clang-tidy、GCC analyzer、MISRA、人工审查与偏离登记 | **未形成全部外部验证及人工签字**；本机未安装 cppcheck/clang-tidy、没有已签收 MISRA 报告，仍属 B8/目标板验收风险 |

**B6 主机软件验收已通过**：所有算法功能、原接口兼容、逐字段异常、安全状态、1 亿拍、独立裁剪、精度矩阵、导出链接以及整库/逐组件覆盖率门槛均已满足。**D8 全工具链、静态分析/人工复核和实板取证未全部关闭**，须在后续针对本版单独完成；不得沿用 B5 的硬件或性能证据。

### B6 每组件独立 f32 代码覆盖率（GCC gcov）

统计严格针对 15 个受影响的 `src/L2/ctrl/observer/dpc_*_f32.c` 及编译产生的对应内联头覆盖，`tools/ci/check_coverage.py --b6-details` 对任一组件行低于 95% 或分支低于 90% **立即报错**，不会用其他模块的高覆盖率抵消。

| 组件 | 行覆盖率 | 分支覆盖率 |
|---|---:|---:|
| SRF-PLL | 82/83（98.80%） | 82/90（91.11%） |
| SOGI-PLL | 59/59（100%） | 31/32（96.88%） |
| ATO | 45/46（97.83%） | 52/56（92.86%） |
| SMO | 98/98（100%） | 111/122（90.98%） |
| Flux | 56/56（100%） | 86/88（97.73%） |
| FRA | 70/70（100%） | 45/48（93.75%） |
| 独立 SOGI | 52/52（100%） | 42/42（100%） |
| DSOGI-PLL | 74/74（100%） | 62/66（93.94%） |
| Freqmeas | 56/56（100%） | 63/66（95.45%） |
| DOB | 50/50（100%） | 59/62（95.16%） |
| DDSRF-PLL | 78/78（100%） | 55/60（91.67%） |
| SOGI-FLL | 61/61（100%） | 69/72（95.83%） |
| EKF | 72/73（98.63%） | 70/76（92.11%） |
| Luenberger | 44/44（100%） | 37/40（92.50%） |
| Relay Tune | 84/84（100%） | 87/94（92.55%） |
| **B6 合计** | **981/984（99.70%）** | **951/1014（93.79%）** |

## 四、固定风险和交接

1. PLL/SMO 启动角资格必须由 L3 判断，`valid=0` 时禁止使用缓存角作为并网或电机启动许可证。
2. 低速磁链方程不可观测；流式 EKF/DOB 对实际采样时间戳、执行量及模型识别有明确假设。
3. DDSRF 运行每拍三角函数；EKF 和 Freqmeas（交越拍）有除法；不能假定 CLA 高速 ISR 可无成本运行。
4. Relay Tune 必须额外限制用户/设备允许注入的能量、注入时长、安全联锁与故障停机，不被库自动启用。
5. 硬件 OCP、Trip Zone/Break、失电网联锁属于 L3/BSP 和设备级保护，单靠本层软件无法交付。

下一完整阶段为 B7 通用调制；只有 B6 最终代码测试通过、Git 提交完成后才能交接。
