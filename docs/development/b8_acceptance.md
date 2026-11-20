# B8 全量回归与无板可闭环阶段验收

> 版本 B8 1.0，2026-11-20；源自 B7 提交 `6ea9aca`。
> 依据 [B0–B8](l0_l2_roadmap.md)、[模块台账](l0_l2_module_inventory.md)、`docs/spec/DPCK_Decisions.md` D1–D13、`docs/spec/DPCK_Coding_Standard.md` 与 `docs/spec/DPCK_Kconfig.md`。
> **本页严格区分“无板软件与跨平台实测已通过项”与“远端静态分析/物理板卡待验收项”，不拿 SIL/QEMU 冒充实板 WCET 或功率级硬件验收。**

## 一、B8 跨平台实测暴露与修复项

在全量 79 个 L1/L2 模块 + M3 的四工具链交叉验证中，暴露并当场修复了两处主机 MinGW 未触发的真实跨平台问题：

1. **TI C2000 CGT 25.11.1.LTS (`cl2000`)**：`src/L2/pe/protect/dpc_fault.c` 使用 `NULL` 但未显式 `#include <stddef.h>`，在 C28x EABI 工具链下报 `error #20: identifier "NULL" is undefined`。已补齐 `#include <stddef.h>` 并全库审计确认无同类遗漏。
2. **MSVC 2019 (`/std:c11 /W4 /WX /fp:strict`)**：`test/unit/L0/core/test_dpc_l0.c` 两处 `TEST_ASSERT_TRUE` 直接传入编译期常量条件触发 `warning C4127`（被 `/WX` 视为错误）。已改为运行时局部变量断言并保持等价验证语义。

## 二、新增与收口的 B8 工程资产

- **统一发布回归脚本** `tools/ci/check_b8_release.py`：提供 `host-full`（全量 79 模块 + M3 + f64 + B4–B7 全量 gcov 门禁）、`install`（`cmake --install` + 独立外部 `find_package(dpck CONFIG REQUIRED)` 消费端 f32/f64 双验证）、`msvc`、`zynq`（CPU0 QEMU + CPU1 静态库 + `arm-none-eabi-size`）、`f2837xs`（C28x + CLA1 + C2000Ware RAM PIL）和 `analyzer`（GCC `-fanalyzer`）六个标准化入口，并已接入 `.github/workflows/m0.yml`。
- **MISRA C:2012 偏离正式台账** [misra_deviations.md](../verification/misra_deviations.md)：完成全库 `DEV-01`..`DEV-05` 标注审计、规则映射、风险缓解与后续人工签收清单。

## 三、可复验 B8 验收命令

```sh
python -B tools/ci/check_tree.py
python -B tools/ci/check_code_style.py --check
python -B tools/codegen/gen_precision.py --check
python -B tools/ci/check_development_plan.py
python -B -m unittest discover -s tools/ci -p "test_*.py"
python -B tools/ci/check_b8_release.py --target host-full --generator "MinGW Makefiles" --coverage
python -B tools/ci/check_b8_release.py --target install --generator "MinGW Makefiles"
python -B tools/ci/check_b8_release.py --target msvc --msvc-generator "Visual Studio 16 2019"
python -B tools/ci/check_b8_release.py --target zynq --arm-gcc "<arm-none-eabi-gcc>" --qemu "<qemu-system-arm>"
python -B tools/ci/check_b8_release.py --target f2837xs --cgt "<TI_CGT_ROOT>" --ware "<C2000WARE_ROOT>"
git diff --check
```

## 四、实际验收结果（逐项记账，无推测）

| 检验类别 | 实测结果 |
|---|---|
| 源码树、代码风格、f64 生成一致、计划一致、Python CI 单测 | **PASS**：432 文件风格通过，79 个 L1/L2 模块一致，16/16 Python CI 单测通过 |
| Host MinGW GCC 8.1.0 全量 79 模块 + M3 + f64 回归 | **98/98 CTest PASS**（浮点陷阱 `DPC_FLOAT_TRAPS=ON` 开启，零警告 `-Werror`） |
| Host D8 覆盖率（全库 + B4/B5/B6/B7 逐批联合门禁） | **PASS**：L0–L2 行 **3962/3973（99.72%）**、分支 **3443/3569（96.47%）**；L3 行 **1302/1377（94.55%）**；<br>B4 100.00%/98.21% · B5 99.64%/96.40% · B6 99.70%/93.79% · B7 99.88%/99.68% |
| Host MSVC（Visual Studio 16 2019，`/std:c11 /W4 /WX /fp:strict`） | **98/98 CTest PASS**：全量 79 模块 + M3 + f64 Release 零警告编译并全部通过 |
| `cmake --install` + 独立外部 `find_package(dpck CONFIG REQUIRED)` | **PASS**：`f32-only`（无 `*_f64.h` 泄漏）与 `f64-enabled` 双模式全量 79 模块独立链接运行通过 |
| Zynq-7000 Cortex-A9 + VFPv3（Vitis 2021.1 `arm-none-eabi-gcc` + QEMU） | **PASS**：CPU0/CPU1 全量 79 模块 + M3 + f64 零警告编译；`zynq_m3_full_qemu` 在 `xilinx-zynq-a9` 上 **1/1 PASS**；<br>全库 `libdpck.a` 体积：`text = 155,781 B`，`data = 0 B`，`bss = 0 B`；`dpck_zynq_pil.elf`：`text = 37,716 B` |
| TI F28377S C28x EABI + FPU32 + TMU0 + CLA1（CGT 25.11.1.LTS） | **PASS**：全量 79 模块 + M3 零警告编过 `--emit_warnings_as_errors`；生成 `lib/dpck.lib`、`lib/dpck_cla.lib` 并链接 C2000Ware RAM PIL `dpck_f28377s.out`（206,940 B） |
| 长期稳定性（10⁸ 拍长跑） | **PASS**：B2/B3/B4/B5/B6/B7 全部适用有状态模块均已独立完成 10⁸ 拍有界与无漂移验证 |
| MISRA C:2012 偏离台账与 CI 规则 | **台账已建档**（[misra_deviations.md](../verification/misra_deviations.md)）；GCC 13 `-fanalyzer`、Clang 18 ASan/UBSan、MSVC 2022、Zynq/F28377S 全量步骤已接入 `.github/workflows/m0.yml` |
| Clang 18 (ASan/UBSan)、GCC 13 `-fanalyzer`、cppcheck/MISRA、clang-tidy 与独立人工签收 | **待远端 Linux CI / 静态分析环境执行与评审签字**（本机未安装 clang/cppcheck/clang-tidy/GCC13） |
| Zynq-7000 / F28377S 实板 PMU WCET、Cache/OCM 抖动、功率板高压/死区/ZVS/并网实验 | **Zynq-7020 PS-only 软件上板验收已于后续基线 `4525081` 完成（168/168 PASS，见 [zynq7020_ps_board.md](../verification/zynq7020_ps_board.md)）**；F28377S 实板、形式化 WCET 及功率板高压/死区/ZVS/并网实验仍待物理板卡与功率硬件验证 |

## 五、B0–B8 阶段总结

截至 B8，**L0–L2 基础算法库（79 个独立可裁剪模块，含 f32 主源与自动生成 f64 镜像）及 M0–M3 纵向应用在无板环境下可完成的软件、跨平台交叉编译、QEMU、安装/导出与覆盖率门槛已全部闭环**。后续推进方向：

1. 在无板期间可转向 **L3 公共运行框架（`app/common`：参数影子、状态机、录波器）** 与 **离线设计/仿真工具链（`dpck_tools/design`）**；
2. 推送至 GitHub CI 执行远端 GCC 13 `-fanalyzer` 与 Clang 18 ASan/UBSan；
3. 物理板卡到位后直接烧录 `dpck_zynq_pil.elf` 与 `dpck_f28377s.out` 收割实板 WCET，并按 D4.2 安全规程开展功率级硬件验证。
