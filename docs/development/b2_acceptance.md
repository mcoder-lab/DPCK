# B2 完整数学基础阶段验收记录

> 当前批次：完整 B2（不再拆分交付） · 起点：B1 `b6f8969` · 日期：2026-11-20。
> B2 仅涉及 L1/math、必要的 L0 数学函数后端、Kconfig/构建/测试/文档；不新增硬件平台和 L3 拓扑。本文件区分软件验收、硬件性能验证与人工评审，不将用户此前 M3 上板结果自动套用到新代码。

## 1. 范围与开发成果

| 模块 | 交付内容 | 状态 |
|---|---|---|
| `MOD_CONST` | 常量及历史 `DPC_M_*` 兼容别名 | 已实现 |
| `MOD_BASIC` | Abs/Min/Max/Sign/Deadband、CPU NaN 安全限幅 | 已实现 |
| `MOD_ANGLE` | 保留单步回绕及角差，新增正区间和角度转换 | 已实现 |
| `MOD_TRIG` | Sin/Cos/Sincos、CPU Atan2 与现有 L0 后端联动 | 已实现 |
| `MOD_FASTMATH` | Reciprocal/Sqrt/Rsqrt、缩放防溢出 Hypot | 已实现 |
| `MOD_INTERP1D` | 保留等距表，增加非等距单调表/预计算间距/有界二分 | 已实现 |
| `MOD_POLY` | 最多 16 系数、Horner、参数与输出范围验证 | 已实现 |
| `MOD_INTERP2D` | 2–64 每轴等距双线性表，固定复杂度运行 | 已实现 |
| `MOD_MATRIX` | 2×2/3×3/4×4，乘法、转置、向量乘，失效输出清零 | 已实现 |
| `MOD_STAT` | Welford 均值、总体方差、最小/最大值、计数上限 | 已实现 |

B2 数学 10 模块 + 既有 L1/DSP 3 模块 + L2 26 模块 = **39 个 L1/L2 模块**。其中 6 个为本轮新增 Kconfig 组件，旧 API 保留。

`MOD_FIXED` Q15/Q31 算术按 B0–B8 路线图**明确后置**；不把它当成 B2 尚未交付的小阶段。B3 的 DSP 滤波及 B4–B7 的控制/测量/调制仍按原路线推进。

## 2. 算法依据与调用边界

- [x] [B2 数学算法设计说明](../algorithms/L1/math/b2.md)：公式、数据域、单位、溢出路径、实时调用约束及不承担的 BSP 职责。
- [x] CPU 与 CLA 范围分离：C99 f32/f64 的公共代码不包含平台私有数学实现；新 CPU Atan2 接口在现有 Host generic、C28x 和 f64 后端补齐。
- [x] f32 手写，L1/L2 f64 全由生成器更新，不手动更改对应镜像。
- [x] Kconfig 唯一配置，`MOD_TRIG`→`MOD_ANGLE`→`MOD_CONST`，其他 B2 功能可独立裁剪。
- [x] 初始化失败安全状态、表只读生命周期、矩阵最大尺寸、Stat 复位/单写者约定明确。
- [x] B0 完成后所有开发的 [开发核对单](development_checklist.md) 作为收尾依据。

## 3. 可重复执行的验证命令

```sh
python -B tools/dpck_tools/ref/L1/math/b2.py --check
python -B tools/codegen/gen_precision.py --check
python -B tools/ci/check_tree.py
python -B tools/ci/check_code_style.py --check
python -B tools/ci/check_development_plan.py
python -B -m unittest discover -s tools/ci -p "test_*.py"
python -B tools/ci/check_configs.py --generator "MinGW Makefiles"
python -B tools/ci/check_module_matrix.py --build --generator "MinGW Makefiles"
python -B tools/ci/check_b2_matrix.py --generator "MinGW Makefiles"
python -B tools/ci/check_b2_longrun.py --generator "MinGW Makefiles"
python -B tools/ci/check_export.py --compile --compiler gcc
```

完整 M3 + 全 B2 数学模块的配置和覆盖率由 [集成检查脚本](../../tools/ci/check_b2_integrated.py) 执行；与只运行原 `host_m3_defconfig` 不同，此配置确保 B2 全部模块纳入实际编译/覆盖率统计：

```sh
python -B tools/ci/check_b2_integrated.py --generator "MinGW Makefiles" --coverage
```

## 4. 最终验证结果

| 项目 | 当前结果 | 说明 |
|---|---|---|
| Python B2 黄金向量/生成器一致性 | **通过** | `tools/dpck_tools/ref/L1/math/b2.py --check`，独立 Python `math` 与 binary32 舍入；f64 镜像生成一致 |
| B2 数学独立配置和 Unity 测试 | **4/4 通过** | libm/poly × f64 关/开，Host Debug 严格警告、浮点异常陷阱和独立 B2 Unity |
| 独立裁剪 | **39/39 通过** | 每个 L1/L2 模块最小 Host 配置实际编译、链接 C++ 公共头并运行对应烟测 |
| Welford 状态长跑 | **通过：1e8 步** | Release 100 个窗口各 1e6 次更新，均值/方差稳定且边界检查通过 |
| M0–M3 软件回归与 B2 集成 | **53/53 通过** | M3 + 全 10 个 B2 数学模块，原有闭环/SIL 与新增 B2 用例全部通过 |
| L0–L2 覆盖率 | **通过 D8 门槛** | gcov 行 **1128/1147=98.34%**（≥95%），分支 **966/1064=90.79%**（≥90%）；含 B2 测试可执行文件 |
| L3 兼容覆盖率 | **行覆盖率通过** | 行 1302/1377=94.55%；分支 1328/1787=74.31%，不虚报为已达到 90% |
| 随机配置构建与 C++ 头文件 | **通过** | `check_configs.py --generator "MinGW Makefiles"`：defconfig 往返、非法配置拒绝、allnoconfig、allyesconfig、4 组随机配置实际构建；独立 39 模块 C++ 头均可编译 |
| f32-only/f64 外部导出与独立链接 | **通过** | `check_export.py --compile --compiler gcc`，消费者仅使用导出包源码及头 |
| Host 严格警告/浮点异常陷阱 | **通过** | MinGW GCC 8.1 Debug，`-Werror` 和 `DPC_FLOAT_TRAPS=ON`；另外 GNU style 检查通过（252 个文件） |
| Python/Kconfig 配置单元测试 | **16/16 通过** | `python -B -m unittest discover -s tools/ci -p "test_*.py"` |
| CI 回归入口 | **已纳入工作流** | `.github/workflows/m0.yml`；当前本地结果不代表远程 GitHub Actions 已执行 |
| Zynq/F28377S CPU/CLA 与实板 WCET | **本次尚未执行** | 目标板真实开销、CLA/TMU Math 和硬件测量需另行验收 |
| MISRA/clang-tidy/ASan/UBSan、人工代码评审 | **本次尚未完整执行** | 本机工具环境有限；标明未执行，不能以 Host 绿灯取代 |

## 5. 重要约束

1. `STAT` 长跑的 1e8 次状态更新分配到 100 个显式复位的窗口；由于每窗口上限 1e6，**不宣称单实例能够无限累积计数**。
2. B2 的实时安全性是函数有界、内存静态和数值域受控，**不是**已在物理板上测量并达到任务调度周期的证明。
3. 对矩阵和多项式的最大系数/输入范围为有意的数值安全契约，调用者不应通过强制转换绕过；输出越界必须可检查。
4. 所有新增功能公开 API 应在 Host/C++、目标架构和未来 B3–B7 引用它们时重新回归；不要用历史上板记录代替新改动的实测。
