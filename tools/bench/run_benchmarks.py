# SPDX-License-Identifier: Apache-2.0
"""Run dpck_bench_all and generate docs/manual/08_performance_benchmarks.md."""

import argparse
import json
from pathlib import Path
import platform
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, required=True, help="Path to built dpck_bench_all executable (libm)")
    parser.add_argument("--poly-exe", type=Path, default=None, help="Optional dpck_bench_all built with BACKEND_TRIG_POLY")
    parser.add_argument("--out", type=Path, default=ROOT / "docs/manual/08_performance_benchmarks.md")
    args = parser.parse_args()

    proc = subprocess.run([str(args.exe), "--json"], capture_output=True, text=True, check=True)
    rows = json.loads(proc.stdout)
    poly_map = {}
    if args.poly_exe is not None:
        proc_p = subprocess.run([str(args.poly_exe), "--json"], capture_output=True, text=True, check=True)
        for item in json.loads(proc_p.stdout):
            poly_map[item["entry"]] = item

    lines = [
        "# 性能基准与 CPU 周期预算（Benchmarks）",
        "",
        "本章节由 `benchmark/bench_all_modules.c` 与 `tools/bench/run_benchmarks.py` 实测生成，覆盖 L1/L2/L3 与 Q15/Q31 定点核心热路径。",
        "",
        f"- **实测主机环境**：`{platform.system()} {platform.machine()}`（`-O2` Release 编译，`rdtsc` + `clock()` 百万次迭代均值）",
        "- **嵌入式目标参考换算说明**：主机 x86_64 周期数反映算法计算密度与相对开销比例；在 **TMS320F28377S（200 MHz，TMU0 内联）** 与 **Zynq-7020 Cortex-A9（667 MHz，VFPv3）** 上建议结合实板 `CPUTimer0` / `PMCCNTR` 验证最坏执行时间（WCET）。",
        "",
        "## 核心热路径实测耗时与周期表",
        "",
    ]
    if poly_map:
        lines.extend([
            "| 层级 | 模块 | 热路径入口 | libm 耗时 (ns) | 内联 POLY 耗时 (ns) | 内联 POLY 周期 (cyc) | 加速比 |",
            "| :--- | :--- | :--- | ---: | ---: | ---: | ---: |",
        ])
        for r in rows:
            p = poly_map.get(r["entry"])
            if p and p["ns_per_step"] > 0.0:
                speedup = r["ns_per_step"] / p["ns_per_step"]
                lines.append(
                    f"| {r['layer']} | {r['module']} | `{r['entry']}` | "
                    f"{r['ns_per_step']:.2f} | {p['ns_per_step']:.2f} | {p['cycles_per_step']:.1f} | {speedup:.1f}x |"
                )
            else:
                lines.append(
                    f"| {r['layer']} | {r['module']} | `{r['entry']}` | "
                    f"{r['ns_per_step']:.2f} | - | {r['cycles_per_step']:.1f} | - |"
                )
    else:
        lines.extend([
            "| 层级 | 模块 | 热路径入口 | 迭代次数 | 实测耗时 (ns/step) | 实测周期 (cycles/step) |",
            "| :--- | :--- | :--- | ---: | ---: | ---: |",
        ])
        for r in rows:
            lines.append(
                f"| {r['layer']} | {r['module']} | `{r['entry']}` | {r['iters']:,} | "
                f"{r['ns_per_step']:.2f} | {r['cycles_per_step']:.1f} |"
            )
    lines.extend([
        "",
        "## 优化对比要点（v1.4.x）",
        "",
        "1. **内联数学后端与原生 `sincos`（#2）**：`dpc_trig_sincos_f32` 在 TMU0 与多项式/CLA 模式下改为头文件内联单次折叠分发，C28x 直接展开 `__sinpuf32` + `__cospuf32`，消除跨编译单元函数调用与额外 `+π/2` 折叠。",
        "2. **Q15/Q31 定点核心核（#6）**：`dpc_trig_sincos_q15`、`dpc_clarke_q15`/`dpc_park_q15`、`dpc_pi_run_q31`、`dpc_svpwm_step_q15` 全程零浮点运算、零除法，适用于无硬件 FPU 的低成本 MCU。",
        "3. **无扰在线改参（#3）**：`dpc_*_update_cfg_*` 在后台或慢环更新离散系数，快环执行路径零额外分支开销。",
        "",
    ])
    args.out.write_text("\n".join(lines), encoding="utf-8", newline="\n")
    print(f"Wrote benchmark report: {args.out} ({len(rows)} modules)")


if __name__ == "__main__":
    main()
