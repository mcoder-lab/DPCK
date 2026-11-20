# B4 L2 控制器与参考生成：完整大阶段验收

> 批次：**完整 B4**（P0、P1、P2 一次交付，不再分期） · 基线 B3 `ce9c6e0` · 日期：2026-11-20。
> 范围：原定 B0–B8 路线中的 L2 控制器、补偿器和参考生成；**不增加平台、不增加功率拓扑**。
> 验收对象是本次版本的主机软件，不把用户过去 M3 上班测试或其他版本的实板结论复制作为本版 B4 硬件验收。

## 1. 交付范围与 ABI 兼容矩阵

B4 范围全部 **16 个组件**：PI、PID、2P2Z、3P3Z、PR、Notch、Ramp、Softstart、Sinegen、Scurve、Gain Scheduling、Feedforward、ADRC、Repetitive、Deadbeat、SMC。其中 **7 个既有模块兼容扩展**（PI、2P2Z、3P3Z、PR、Notch、Ramp、Softstart），**9 个新增**（PID、Sinegen、Scurve、Gainsched、FF、ADRC、Repetitive、Deadbeat、SMC）。

- [x] PI 旧接口/旧状态结构不动，新增独立高级 PI 结构；抗饱和三模式（条件积分、积分钳位、回算）、积分冻结、动态上下限和实际输出无扰预置。
- [x] PID 支持 2DOF 比例参考权重、测量值微分一阶滤波、条件积分抗饱和、冻结和预置；运行路径无除法。
- [x] 2P2Z/3P3Z 继续两阶段运行与实际施加值反馈，新增跟踪预置与显式清历史换系数；不默许无扰参数迁移。
- [x] PR 保留旧单节接口；新增不超过四路准谐振多谐波 Bank 和 CPU 基频调谐；调谐成功清全部状态，失败保留旧状态。Bank 总限幅不反向同步全部支路，限幅分配仍属应用级风险。
- [x] Notch 支持重新设计中心频率和清状态；Ramp/Softstart 支持预置和保留进度动态换速率，保持原 enable=0 清零行为。
- [x] Sinegen 提供正负频率与有界 [0,2π) 相位更新；Scurve 提供 jerk、加速度、速度限制，终点安全捕获但不保证突然改目标时 jerk 全程连续。
- [x] Gain Scheduling、FF、LESO-ADRC、固定窗口 Repetitive、一阶 Deadbeat、带边界层 SMC，分别具有清晰的独立状态和有限计算边界。
- [x] 每个新增模块有独立 `MOD_*` Kconfig，聚合头 `include/dpck.h` 与模块裁剪烟测可见，启用 f64 时全部从 f32 主源生成对应对外 API。
- [x] **L1 23 个＋L2 35 个＝58 个模块**；不包含 L3 传感模块，也不将 CLA 模块计作通用 Kconfig 模块。
- [x] 算法公式、输入域、调参同步、运行复杂度、抗饱和风险及误差边界见 [B4 控制与参考设计](../algorithms/L2/ctrl/b4.md)。

## 2. 完整 Host 测试命令

```sh
python -B tools/ci/check_tree.py
python -B tools/ci/check_code_style.py --check
python -B tools/codegen/gen_precision.py --check
python -B tools/dpck_tools/ref/L2/ctrl/b4.py --check
python -B tools/ci/check_development_plan.py
python -B -m unittest discover -s tools/ci -p "test_*.py"
python -B tools/ci/check_b4_matrix.py --generator "MinGW Makefiles"
python -B tools/ci/check_b4_longrun.py --generator "MinGW Makefiles"
python -B tools/ci/check_module_matrix.py --build --generator "MinGW Makefiles"
python -B tools/ci/check_configs.py --generator "MinGW Makefiles"
python -B tools/ci/check_export.py --compile --compiler gcc
python -B tools/ci/check_b4_integrated.py --generator "MinGW Makefiles" --coverage
git diff --check
```

B4 的单独四配置矩阵禁用 M1/M2/M3，分别执行 `BACKEND_TRIG_LIBM/POLY` × `ENABLE_F64=n/y`。整库集成配置则启用 M3、全部 B2 数学、B3 DSP 与 B4 控制/参考；覆盖率来自 `-DDPC_COVERAGE=ON` 的 GCC gcov，运行 CTest 后汇总，严格门槛按 D8 L0–L2 行≥95%、分支≥90%。

## 3. 已取得的本机软件证据

| 验收项 | 本版结果 | 实际证据与解释 |
|---|---|---|
| 算法 Python 数值参考与黄金文件 | **通过** | `tools/dpck_tools/ref/L2/ctrl/b4.py --check`，独立递推生成 f32/f64 黄金序列 |
| 精度镜像一致性 | **通过** | `gen_precision.py --check`，不允许手改 f64 |
| B4 Unity 行为与非法参数 | **通过** | 逐拍 PID/PI/2P2Z/3P3Z/PR/Notch/FF/GainSched/ADRC/SMC/Repetitive/Deadbeat/Sinegen/Scurve；新模块 init 逐字段的非有限/边界检查、复位/冻结/饱和，以及 PI/PID 跟踪后首拍精确衔接 |
| 4 组独立 B4 配置 | **4/4 通过** | libm/poly 与 f32-only/f64-on，MinGW GCC、严格警告、浮点异常陷阱 |
| 1 亿步稳定性长跑 | **通过** | `dpck_b4_longrun` Release，100,000,000 次高级 PI 回算与 Repetitive 更新，期间抽样检查状态有限/输出边界 |
| 58 模块独立配置/构建/C++ 头/烟测 | **58/58 通过** | `check_module_matrix.py --build`，逐模块独立选择、编译/链接与运行 |
| 旧 M0–M3 + 全 B2/B3/B4 软件回归 | **74/74 通过** | `check_b4_integrated.py --coverage`，含 L3 既有闭环场景与 B4 黄金单元 |
| L0–L2 行覆盖率 | **99.05% 通过** | gcov `2084/2104`，要求≥95% |
| L0–L2 分支覆盖率 | **93.88% 通过** | gcov `1840/1960`，要求≥90%；首次 86.55% 未达标后逐字段补测，未放宽门槛 |
| L3 回归行覆盖率 | **94.55%** | gcov `1302/1377`，达到原有 L3 ≥85% 行门槛 |
| L3 回归分支覆盖率 | **74.31%** | gcov `1328/1787`，**不能宣称 L3 分支达到 L0–L2 的 90%** |
| Kconfig/随机配置实际构建 | **通过** | `check_configs.py`：defconfig 往返、非法配置拒绝、allnoconfig、allyesconfig、四种随机配置编译/烟测 |
| f32/f64 独立导出包编译/链接 | **通过** | `check_export.py --compile --compiler gcc`，纯包消费者独立使用 |
| 源码风格、树与文档守卫 | **通过** | C99/C++ 头、代码风格、源码树、规划与 Kconfig 16 个 Python 单元测试 |
| GitHub Actions GCC13 / Clang18 / MSVC | **检查规则已写入，尚未在此次本机执行远端工作流** | 流程加入 B4 参考、矩阵/长跑/集成，失败为硬阻断；不得把定义等同于运行结果 |
| Zynq-7000 / F28377S CPU/CLA 编译与实板 | **待目标工具链与开发板验证** | 本次只验证 Host；新增 B4 默认没有重新测量物理设备 WCET |
| MISRA C:2012、cppcheck、clang-tidy、GCC analyzer、ASan/UBSan、人工审核 | **未取得全部本版证据** | 不以 MinGW `-Werror`/浮点异常陷阱代替这些独立验证 |
| WCET、栈高水位、控制系统物理闭环稳定裕量 | **待实板测量** | 新 PR Bank ≤4 段与 sincos 调用尤其需要周期预算及稳定性评审 |

上表中“通过”仅针对实际运行的本机软件项；不存在所有 D8 条件都已关闭的暗示。

### B4 单模块独立覆盖率详情（本次完整复测）

`check_b4_integrated.py --coverage` 调用 `check_coverage.py --b4-details`，按 16 个 B4 f32 手写组件分别聚合其 `src/` 和 `include/` 源码行及 gcc/gcov 分支，**不会用其他 L1/L2 模块的测试数据抬高 B4 子集统计**。所有 B4 组件行覆盖率均为 100%，分支覆盖率最低 92.86%，每项分别达到 95% / 90%：

| B4 模块 | 覆盖行数 | 已执行分支 |
|---|---:|---:|
| PI | 110/110 | 85/90（94.44%） |
| PID | 61/61 | 68/70（97.14%） |
| 2P2Z | 36/36 | 26/26（100%） |
| 3P3Z | 37/37 | 26/26（100%） |
| PR | 82/82 | 107/108（99.07%） |
| Notch | 30/30 | 28/28（100%） |
| Ramp | 33/33 | 44/44（100%） |
| Softstart | 22/22 | 13/14（92.86%） |
| Sinegen | 33/33 | 42/42（100%） |
| Scurve | 44/44 | 35/36（97.22%） |
| Gainsched | 29/29 | 42/42（100%） |
| FF | 26/26 | 38/38（100%） |
| ADRC | 45/45 | 42/42（100%） |
| Repetitive | 31/31 | 34/34（100%） |
| Deadbeat | 24/24 | 28/28（100%） |
| SMC | 47/47 | 57/60（95.00%） |
| **B4 合计** | **690/690（100%）** | **715/728（98.21%）** |

未执行的分支仍以具体源码为准可继续细化；以上为本次 MinGW GCC 8.1 主机结果，不等同于 TI/ARM 目标编译器的分支或实板覆盖率。

## 4. 兼容、失效及后续核对

1. **旧 API 保留**：PI `dpc_pi_f32_t` 的内联运行和 CLA 调用路径未替换；2P2Z/3P3Z、PR、Notch、Ramp、Softstart 旧默认语义未改变。新增 `track` 与 `set_cfg/retune` 在状态切换前必须由调用者与任务同步。
2. **控制饱和**：本层仅处理浮点目标的数值限幅，无法替代 PWM 实际施加值的最小导通、Trip Zone 或硬件比较器。PR Bank 的总限幅尚无各支路回灌，原始模式组合需由系统级饱和分配设计完成。
3. **目标变化和模型失配**：Scurve 的终点瞬时停机、Deadbeat 的精确对象模型假设、ADRC 的一阶估计、SMC 的边界层带宽及 Repetitive 的固定周期假设，都需要 L3 应用实际性能确认。
4. **旧历史硬件结果**：用户确认 M3 之前已有实板测试；这些是历史使用背景，不等于本次新 B4 代码实测。
5. **下一阶段边界**：后续 B5 仍处理 L2 测量和软件保护，本次没有引入新平台、功率拓扑或扩充 L3。

## 5. 结论

**B4 全部 P0/P1/P2 控制和参考算法已实现，本机主机软件验收达到要求；真实目标板、全部静态分析工具和实测 WCET 属于单独待取证项。** 最终 Git 提交哈希与工作区清洁情况以最终提交结果为准，不能预先填写。
