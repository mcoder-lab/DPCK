# B0 基线与质量工程验收记录

> 批次：B0 · 变更起点：`main@77cd099` · 日期：2026-11-20。
> 本批次 B0-01–B0-06 均已实现；Host 主机软件验收通过，正式 D8 目标板周期数与人工审查仍须按后续变更单独留证。历史 M0–M3 软件报告和用户说明的 M3 之前上板测试是**此前版本**的证据，不自动覆盖本次改动；本次不宣称重新完成上板 WCET/安全验收。

## B0 工作清单

- [x] B0-01：建立 [L0/L1/L2 33 个通用 Kconfig 模块台账及缺失项](l0_l2_module_inventory.md)。
- [x] B0-02：记录并按现行 D1–D13/规范优先级裁决主要设计差距（台账 G01–G12）。
- [x] B0-03：导出 f64 头文件与源码清单保持一致；新增独立消费端编译/链接验证脚本。
- [x] B0-04：主机测试解除 PI 必选条件；L1/L2 模块按生成清单独立登记烟测，历史 M 回归保留。
- [x] B0-05：新增逐个模块独立 Kconfig/源码清单验证工具，支持选定模块独立编译与烟测；保留 f64 自动生成一致性。
- [x] B0-06：建立 [B0–B8 总规划](l0_l2_roadmap.md)、[每次开发核对清单](development_checklist.md)、[模块交付模板](module_delivery_template.md)，README 有入口。

> 上述勾选表示**已完成实施**；下述验证结果决定能否关闭 B0。编译和测试探针只覆盖可构建性及少量确定性数值，不冒充所有模块完整 D8 行为测试。

## 可复现的验证命令

在仓库根目录执行。Windows/MinGW 示例；如使用其他 CMake 生成器，替换 `--generator`。

```sh
python -B tools/ci/check_tree.py
python -B tools/ci/check_development_plan.py
python -B tools/ci/check_code_style.py --check
python -B tools/codegen/gen_precision.py --check
python -B -m unittest discover -s tools/ci -p "test_kconfig*.py"
python -B tools/ci/check_configs.py
python -B tools/ci/check_module_matrix.py
python -B tools/ci/check_module_matrix.py --build --generator "MinGW Makefiles"
python -B tools/ci/check_module_matrix.py --module MOD_FRA --build --generator "MinGW Makefiles"
python -B tools/ci/check_module_matrix.py --module MOD_FAULT --build --generator "MinGW Makefiles"
python -B tools/ci/check_export.py --compile --compiler gcc
cmake -S . -B build/host-b0 -G "MinGW Makefiles" -DDPC_DEFCONFIG=host_m3_defconfig -DCMAKE_BUILD_TYPE=Debug -DDPC_FLOAT_TRAPS=ON
cmake --build build/host-b0 --parallel 4
ctest --test-dir build/host-b0 --output-on-failure --no-tests=error
```

## 验证结果与保留项

| 项目 | 结果 | 说明 |
|---|---|---|
| 源码树/精度生成/风格 | **通过** | `check_tree.py`、`gen_precision.py --check`，代码风格 222 文件通过 |
| 33 个 L1/L2 独立配置与源文件清单 | **33/33 通过** | 各自无 L3 应用/历史阶段意外依赖，检查源码清单 |
| L1/L2 单模块独立构建/烟测 | **33/33 通过** | MinGW Release，每个模块独立配置、C/C++ 构建、对应 CTest smoke |
| f32-only/f64 导出文件匹配 | **通过** | 两类导出包仅使用包内全部源码和头文件，GCC 独立编译/链接并运行消费者 |
| 完整 host M3 软件回归 | **47/47 通过** | MinGW Debug + 浮点异常陷阱；33 个模块烟测 + 原有 14 项 CTest |
| C++ 头、Kconfig UI、既有 defconfig | **通过** | Kconfig UI/布局单测 11/11，原 defconfig 往返检查、非法配置拒绝、随机配置生成，C++ 公共头检查 |
| Zynq/F28377S 目标板 WCET | 非本次执行 | 不将已有上板测试声明为新代码的测量 |
| D8 全模块覆盖与新算法长跑 | B1–B8 工作 | B0 不新增算法，不宣称全量 D8 完成 |

## 已知限制

1. 新增 `module_MOD_*_smoke` 是模块独立选择、编译、链接与基础数值检查。复杂控制器和观测器的完整黄金向量、极限输入、长跑仍需 B4–B7 模块专有测试完成。
2. `tools/ci/check_module_matrix.py` 默认验证全部模块配置；启用 `--build` 才执行独立编译/烟测。平台构建与板级测试为单独验收步骤。
3. 未来批次应在本文件追加对应版本的实际命令和结果，不复用旧版“通过”。
