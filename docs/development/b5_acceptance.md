# B5 L2 测量与软件保护：完整大阶段软件验收

> 批次：**完整 B5**（P0/P1/P2 一次交付、不拆分）；基线 B4 `0cf0a61`；
> 遵循 `docs/spec/DPCK_Decisions.md` D1–D13、C99 规则、D8 软件门槛与 B0–B8 计划。
> **软件测试≠目标板硬件保护验收**。当前验收数据仅对应此版代码，未直接复用用户过去 M3 的实板结论。

## 一、开发范围

**12 个 B5 组件**：保留原有 ADC Cal、RMS、Power、ZCD、Threshold、Fault 的已有结构和运行接口（并行增加新接口）；新增 NTC、Energy、I²t、Derate、THD、Plausibility **6 个独立 `MOD_*`**。L1 有 23 个、L2 有 41 个通用独立模块，合计 **64 个**，不计 L3 与 CLA 目标专属选项。

- [x] ADC Cal：上电零偏 [4,4096] 样本累积、静态零点发布；不足时拒绝、非法输入不累积。
- [x] RMS：原指数估计不变；新定长移动平方窗与同步整周期 RMS。
- [x] Power：原单相功率/PF 不变；新三相有功/瞬时 p-q 平均无功/视在功率/PF。
- [x] ZCD：原对称滞回及初次极性判定持续回归。
- [x] NTC：五节点单调温度/ADC 比值插值、越量程/断路/短路安全失败。
- [x] Threshold：旧高限完整保留；新高/低独立滞回、去抖、NaN/Inf 数值锁存。
- [x] Fault：原 bit API 保留；新优先级与软件重试掩码/限额/人工复位。
- [x] Energy：Kahan 积分、正负有功累计、饱和锁存与 Wh 读取。
- [x] I²t：正超额平方电流积累、热退火、过预算锁存和异常立即跳闸。
- [x] Derate：高温线性降额、非有限温度强制零许可。
- [x] THD：同步整周期 Goertzel 基波与 2..8 次谐波比，零基波拒绝。
- [x] Plausibility：冗余测量去抖、恢复资格、任一路 NaN/Inf 立即故障。
- [x] 新模块独立 Kconfig，聚合头可见，f64 仅由 f32 模板生成；保持旧功能的 f32/f64 ABI 与默认执行路径。

详细数学公式、符号、上下限、调参时序、模型适用条件与硬件安全边界：[B5 测量和保护算法设计](../algorithms/L2/pe/b5.md)。

## 二、验收脚本

```sh
python -B tools/ci/check_tree.py
python -B tools/ci/check_code_style.py --check
python -B tools/codegen/gen_precision.py --check
python -B tools/dpck_tools/ref/L2/pe/b5.py --check
python -B tools/ci/check_development_plan.py
python -B -m unittest discover -s tools/ci -p "test_*.py"
python -B tools/ci/check_b5_matrix.py --generator "MinGW Makefiles"
python -B tools/ci/check_b5_longrun.py --generator "MinGW Makefiles"
python -B tools/ci/check_module_matrix.py --build --generator "MinGW Makefiles"
python -B tools/ci/check_configs.py --generator "MinGW Makefiles"
python -B tools/ci/check_export.py --compile --compiler gcc
python -B tools/ci/check_b5_export.py --compiler gcc
python -B tools/ci/check_b5_integrated.py --generator "MinGW Makefiles" --coverage
git diff --check
```

独立 B5 精度矩阵在 M1/M2/M3 未选的情况下运行 libm/poly × f32/f64，须通过；集成矩阵包含全部 B2+B3+B4+B5/M3，并运行 GCOV。B5 每个受影响源文件按 f32 独立累计行及分支数，观察子集覆盖率，不用高覆盖的 L1/B4 模块掩盖局部弱点。

## 三、验证结果（以本次最终复测为准）

| 验证项目 | 状态与证据 |
|---|---|
| Python 物理黄金向量 | **通过**：`tools/dpck_tools/ref/L2/pe/b5.py --check`；修正过独立参考的 I²t 锁存期不得继续冷却的错误 |
| f32/f64 自动生成、公开头 | **通过**：严格 MinGW GCC C99、f64 生成、C++ 头文件构建 |
| B5 独立精度与数学后端 | **4/4 通过**：全部专用黄金/边界用例在独立配置中运行 |
| 100,000,000 拍长跑 | **通过**：Energy/RMS/I²t/Plausibility 持续更新且状态有界 |
| M0–M3 与 B2–B5 软件集成 CTest | **81/81 全部通过**：扩展非法参数、Fault 优先级、THD 内部错误和传感器去抖后完整重跑 |
| L0–L2 覆盖率 | **通过**：行 2538/2559（99.18%），分支 2216/2350（94.30%），严格超过 D8 ≥95%/≥90% |
| B5 本批源文件覆盖率 | **通过**：行 554/556（99.64%）、分支 428/444（96.40%）；12 个模块分别行≥95%、分支≥90%，见下表 |
| 逐模块独立裁剪／C++ 头／Smoke | **64/64 通过**：每个模块仅独立选中对应 Kconfig 及其依赖，严格 GCC C99 编译、C++ 公开头和烟测实际执行 |
| Kconfig allnoconfig/allyes/随机配置和非法配置拒绝 | **通过**：defconfig 往返、非法配置拒绝、allnoconfig、allyesconfig 和随机配置实际构建/烟测 |
| f32/f64 导出包外部消费端编译及链接 | **通过**：既有 Host M0/M3 导出包及新增专用 B5 全模块 f32/f64 导出；独立 C99 consumer 严格编译、链接、运行成功 |
| GitHub CI GCC13/Clang18/Windows MSVC | **规则已接入，远端任务尚未运行**：不得把编写工作流当运行证明 |
| Zynq-7000、F28377S CPU/CLA、实际电路带宽/栈/WCET | **待目标工具链和实板取证** |
| MISRA、clang-tidy、cppcheck、ASan/UBSan、人工评审 | **未获得本机完整验证证据**；MinGW -Werror 与浮点异常陷阱不代替独立审核 |
| 独立硬件过流比较器与 PWM Trip Zone/Break | **L3/BSP 和设备级要求，B5 软件不代替** |

软件门槛已由 MinGW GCC/Gcov 满足；本次仅 Host 软件验收通过。尚未运行目标板实测、全部静态分析工具和远端 CI，不能宣称 D8 所有硬件和人工审查项目已经关闭。

### B5 每组件独立覆盖率

此表由 `python tools/ci/check_b5_integrated.py --coverage` 调用 `--b5-details` 自动检查，按 f32 `include/L2/pe` + `src/L2/pe` 匹配文件，未使用其他模块的覆盖率掩盖局部不足。

| 组件 | 行覆盖率 | 分支覆盖率 |
|---|---:|---:|
| ADC Cal | 42/42（100%） | 35/36（97.22%） |
| RMS | 78/78（100%） | 58/62（93.55%） |
| Power | 57/57（100%） | 12/12（100%） |
| ZCD | 21/21（100%） | 13/14（92.86%） |
| NTC | 38/39（97.44%） | 39/40（97.50%） |
| Energy | 33/33（100%） | 24/24（100%） |
| THD | 52/53（98.11%） | 48/50（96.00%） |
| Threshold | 85/85（100%） | 69/74（93.24%） |
| Fault | 50/50（100%） | 26/26（100%） |
| I²t | 34/34（100%） | 38/38（100%） |
| Derate | 24/24（100%） | 26/26（100%） |
| Plausibility | 40/40（100%） | 40/42（95.24%） |
| **B5 合计** | **554/556（99.64%）** | **428/444（96.40%）** |

## 四、风险登记和交接

RMS 周期结束必须由可信 PLL/ZCD 同步，失锁时禁用旧整周期数据；THD 仅统计配置范围和同步整周期内的谐波，不能直接宣称符合并网标准。P/Q 的定义以文档中三相 `αβ` p-q 理论为准。NTC 需要实测标定/热耦合，I²t 的温升模型和 Derate 阈值取决于被保护硬件，不可在没有硬件 OCP 时使用本层软件限幅当唯一保护。Fault 的 `retry` 仅软件资格，不检查源故障消除，不自行发出 PWM 使能。B5 不引入任何新平台或功率拓扑，下一完整软件阶段仍为 B6。
