<div align="center">

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/assets/banner-dark.svg">
  <img alt="DPCK — Digital Power Conversion Kit" src="docs/assets/banner-light.svg" width="100%">
</picture>

<br/>

[![CI](https://github.com/mcoder-lab/DPCK/actions/workflows/ci.yml/badge.svg)](https://github.com/mcoder-lab/DPCK/actions/workflows/ci.yml)
[![Docs](https://img.shields.io/badge/docs-GitHub%20Pages-009688.svg)](https://mcoder-lab.github.io/DPCK/)
[![Release](https://img.shields.io/github/v/release/mcoder-lab/DPCK?include_prereleases&sort=semver)](https://github.com/mcoder-lab/DPCK/releases)
[![License](https://img.shields.io/badge/license-Apache--2.0-blue.svg)](LICENSE)
[![Standard](https://img.shields.io/badge/C-99%20%7C%20MISRA%20C%3A2012%20target-00599C.svg)](docs/verification/misra_deviations.md)
[![Targets](https://img.shields.io/badge/targets-F2837x%20%7C%20Zynq--7000%20%7C%20STM32%20Cortex--M%20%7C%20Host-2ea44f.svg)](#verified-performance--target-platforms)

<br/>

**English** · [简体中文](README.zh-CN.md)

[Quick start](#quick-start) · [Examples](examples/) · [Numerical results](#numerical-results) · [Porting](#configuration-and-porting) · [Maintenance](#maintenance-and-adoption) · [Releases](https://github.com/mcoder-lab/DPCK/releases)

</div>

# DPCK · Digital Power Conversion Kit

Build a power converter or motor controller in **C99**, test it on a PC, then take the same control code to
**TI C2000, STM32 Cortex-M or Zynq-7000**. Your firmware supplies the samples, timing and peripheral drivers.
DPCK keeps state in caller-owned structures and requires no heap allocation in the control loop.

Choose from [121 configurable modules](docs/manual/02_modules_catalog.md) and [42 Studio examples](examples/catalog.json).
Start with a single PI controller or follow a complete control loop.

| What you want to build | Start here | What you can inspect |
|---|---|---|
| 48 V to 12 V Buck converter | [Closed-loop simulation](examples/host_buck_sim/) | Output voltage, inductor current and frequency response |
| PMSM drive | [Dual-loop FOC](examples/host_foc_dual_loop/) | Current and speed loops, rate division and parameter updates |
| Battery or PV system | [Energy examples](examples/host_energy_suite/) | MPPT, charge sequencing and bidirectional current reversal |
| Grid converter | [PFC and inverter examples](examples/host_pfc_dcac_suite/) | Rectification, grid synchronization and grid-forming control |

## Quick Start

Use Python 3.10+, CMake 3.20+, Ninja and C/C++ compilers with C99 and C++11 support.
Run these commands in Bash or PowerShell. On Windows with MSVC, use Developer PowerShell.
If you already have a checkout, start at the repository root and skip the first two lines.

```sh
git clone https://github.com/mcoder-lab/DPCK.git
cd DPCK
python -m pip install -r tools/requirements.txt
cmake -S . -B build/try-dpck -G Ninja -DCMAKE_BUILD_TYPE=Release -DDPC_DEFCONFIG=host_all_defconfig
cmake --build build/try-dpck --parallel 4
ctest --test-dir build/try-dpck --output-on-failure --no-tests=error
python tools/ci/numerics_report.py --summary build/try-dpck
```

The last command prints per-precision errors and an energy error budget. To run a converter simulation
without a board, install the library locally and build the Buck example as a separate CMake project.

```sh
cmake --install build/try-dpck --prefix build/dpck-install
cmake -S examples/host_buck_sim -B build/try-buck -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$PWD/build/dpck-install"
cmake --build build/try-buck
./build/try-buck/dpck_host_buck_sim build/try-buck
```

Look for `final Vout = 12.0000 V` and `PASS: dpck_host_buck_sim completed.` in the output.
The [example](examples/host_buck_sim/) shows how to plot `buck_scope.dpck` and `buck_fra.dpck`
from `build/try-buck`. The 32-point plant sweep spans 200–6250 Hz. The [offline design check](docs/verification/design_and_bindings.md#buck-fra)
shows why a 55° target at 2 kHz can coexist with a second falling crossing near 2.43 kHz with only 11° of phase reserve.

### Virtual power lab

Install the optional lab dependencies with `python -m pip install -r tools/requirements-lab.txt`.
Open **Buck 实验室** in DPCK Studio or set `PYTHONPATH=tools` and run
`python -m dpck_tools.lab --out build/buck-tuned`. Compare a nominal step with the largest overshoot
across 324 scenarios per finalist. The [lab guide](docs/verification/design_and_bindings.md#buck-lab)
covers the models, constraints, C coefficients and [Studio view](docs/assets/studio-buck-lab.png).

Add `--stress` to [test transients](docs/verification/design_and_bindings.md#buck-transients)
before exporting coefficients. Compare load steps, input sags, ADC noise and fractional PWM delay
across component tolerances in [Studio](docs/assets/studio-buck-stress.png).

Use [multi-objective tuning](docs/verification/power_lab.md) with `--robust` to compare
[Bode plots](docs/assets/studio-bode.png), gain and delay margins, peak sensitivity and
transient errors with capacitor ESR, dead time, PWM quantization and sampling jitter.
The **多拓扑实验室** tab also runs the C controllers for [Boost, bidirectional Buck/Boost and half-bridge LLC](docs/assets/studio-llc.png).
Each default PI search evaluates 81 combinations and exports the selected loop configuration.

**Upgrading from 1.x?** The 2.x configuration replaces M1/M2/M3 presets with module and application
selections. Check the [migration notes](CHANGELOG.md) and choose a [current preset](configs/) before rebuilding.

## Numerical results

The full host profile runs **17,059,210 checks per precision**. Repeat them after changing a compiler or algorithm
with `cmake --build build/try-dpck --target check_numerics`. Results are saved to `numerics-f32.json` and
`numerics-f64.json` in the build directory.

| Workload | Measured result | Trade-off |
|---|---|---|
| [Bidirectional metering](docs/verification/numerics.md#energy-error-budget), 1 million pairs of +1000 W and −999 W at 1 ms | Absolute net error fell from 0.07251 to 0.000366 J | Product compensation uses more arithmetic and the same state |
| [Nonuniform interpolation](docs/verification/numerics.md#连续查表的误差与性能), walking adjacent intervals in both directions | Median cached query time fell from 19.4 to 4.8 ns | One index per stream. For frequent large jumps, use the uncached lookup |
| [High-pass decay](docs/verification/numerics.md#high-pass-filter), one-unit steps on a large DC bias | Stuck or inaccurate outputs fell from 516,096 to 0 in 524,288 checks | Same state size. A sign check preserves the previous arithmetic order on reversals |
| [RMS after a pulse](docs/verification/numerics.md#强脉冲后的滑窗-rms), window sizes 1–64 | Out-of-tolerance readings fell from 129,024 to 0 out of 131,072 | Constant-time updates, up to 64 squares summed per read |

These single-precision results use specific inputs on a Windows host with GCC 8.1.
See the [test definitions and tolerances](docs/verification/numerics.md) before comparing platforms.
Measure worst-case execution time on the target.

<details>
<summary>Measurement APIs and examples</summary>

**Measure ripple on a DC bias.** With `MOD_RMS`, pass 1–64 signed samples to
`dpc_rms_ac_block_f32(samples, count, &ac)` and check for `DPC_OK`. It removes the block mean
without adding state to the sampling loop. Use raw samples, since the RMS window stores squares.
See the [C example and precision tests](docs/verification/numerics.md#ac-rms).

**Read the crest factor.** With `MOD_RMS`, call `dpc_rms_window_crest_f32(&window, &factor)` on
a full RMS window to measure peak magnitude divided by RMS, including DC. No extra sampling state is needed.
An empty or partial window returns `DPC_ERR_STATE`. All-zero stored squares return `DPC_ERR_RANGE`.
See the [C example](docs/verification/numerics.md#window-crest-factor).

**Meter both directions.** With `MOD_ENERGY`, initialize a `dpc_energy_split_f32_t` once using
`dpc_energy_split_init_f32(&meter, seconds_per_sample)`. Call `dpc_energy_split_run_f32(&meter, watts)`
for each sample and check its status. Positive power increments `meter.forward`, negative power increments
`meter.reverse` by magnitude. Use `dpc_energy_wh_f32` on either counter for Wh and
`dpc_energy_split_net_f32(&meter)` for compensated net joules. Each counter clamps independently at
1 billion joules. After either saturation flag is set, the net only reflects recorded energy.
For near-cancelling flows, use `dpc_energy_split_precise_f32` in place of the regular update to
compensate product rounding. It uses the same state and takes more arithmetic. Disable fast math and
floating-point contraction. See the [C example and measurements](docs/verification/numerics.md#energy-split).

</details>

## Maintenance and adoption

[@mcoder-lab](https://github.com/mcoder-lab) maintains DPCK, reviews changes and manages releases.
For example, [v1.6.0](https://github.com/mcoder-lab/DPCK/releases/tag/v1.6.0) added bumpless PI retuning
and addressed charger timing drift during long runs. See the [change log](CHANGELOG.md) and
[six CI jobs for that revision](https://github.com/mcoder-lab/DPCK/actions/runs/45532044002).

The [Zynq-7020 board report](docs/verification/zynq7020_ps_board.md) records 168 passing software tests
on the v1.0.0 baseline. The processor ran on hardware with simulated ADC and PWM signals.
The tests did not exercise a physical motor or power stage.

The maintainer reports that multiple companies use DPCK. If your team can share its experience,
[describe your integration](https://github.com/mcoder-lab/DPCK/issues/new?template=integration.yml).
The target, modules and validation stage help prioritize regression tests. Company names are optional.

## Architecture

DPCK enforces a strict unidirectional **L3 → L2 → L1 → L0** dependency hierarchy verified automatically in CI (`tools/ci/check_tree.py`). All compiler, instruction-set, and silicon differences are isolated in `L0` and `port/`.

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/architecture-dark.svg">
    <img alt="DPCK Four-Layer Unidirectional Architecture" src="docs/assets/architecture-light.svg" width="100%">
  </picture>
</p>

<details>
<summary><strong>Explore all 121 Kconfig-selectable modules (L0 – L3 &amp; CLA1)</strong></summary>

| Layer | Directory | Modules & Highlights |
|---|---|---|
| **L0 Core & Port** | `include/L0/core/` · `port/` | Unified `dpc_f32_t` / `dpc_f64_t` / `dpc_q15_t` / `dpc_q31_t` ABI, non-finite & denormal protection, RAMFUNC/FASTDATA macros, memory barriers, inline `POLY`/`TMU0`/`VFPv3` backends, version & Kconfig SHA-256 |
| **L1 Math & DSP (24)** | `include/L1/{math,dsp}/` | Angle wrapping, inline `sincos`, fastmath, 1D/2D LUT, 3×3 matrix, Horner polynomials, Welford stats, Q15/Q31 fixed-point `dpc_qmath`; Clarke/Park, LPF1/HPF1, DF2T Biquad, FIR, moving average, median, diff, integrator, Goertzel, SDFT, symmetrical components, 1D Kalman |
| **L2 Control & PE (58)** | `include/L2/{ctrl,pe}/` | PI / PI-Q31 / 2DOF PID / 2P2Z / 3P3Z / PR / Notch (all with bumpless online `update_cfg`) / Repetitive / ADRC / SMC / Deadbeat / FF / GainSched / Ramp / S-Curve / SoftStart / SineGen; SRF/SOGI/DSOGI/DDSRF-PLL, SOGI-FLL, ATO, SMO, Flux, EKF, Luenberger, DOB, FRA, RelayTune; SVPWM/Q15, SPWM, DPWM, THI, Overmod, Deadtime Comp, SPS/EPS, PFM, Interleave, Burst, MinPulse, Dither; ADC Cal, RMS, Power, Energy, THD, NTC, ZCD, I²t, Derate, Plausibility, Threshold, Fault Latch |
| **L3 Frameworks & Apps (37)** | `include/L3/app/` | **Common (6)**: FSM, RateDiv, ParamShadow, Seq, Scope, AppCommon · **DC-DC (10)**: Buck, Sync Boost, Interleaved Buck, FSBB, PSFB, DAB-SPS, DAB-EPS, Half-Bridge LLC, **Full-Bridge LLC (PFM+PSM+HB+SR)**, **Bidir CLLC (Dead-Dwell)** · **PFC / Rectifier (4)**: Boost, Totem-Pole, 3-Level Vienna, **3-Ph Bidir AFE (SVPWM Regen)** · **DC-AC (3)**: 1-Ph Inverter, 3-Ph Grid-Tie, Grid-Forming VSG PCS · **Energy (3)**: MPPT, Battery Charger, Bidir DC-DC · **Motor & Servo (8+3)**: Encoder/Hall/SMO/MTPA+FW/HFI FOC, 3-Loop Position Servo, 6-Step BLDC, Parameter ID, FOC Current Loop, Enc/Hall Sensors |
| **TI CLA1 Kernels (2)** | `include/L2/` · `include/L3/` | Zero-overhead C28x CLA1 coprocessor kernels: `CLA_MOD_PI` (`dpc_cla_pi_run_f32`) & `CLA_MOD_FOC_CURRENT` (`dpc_cla_foc_current_run_f32`) |

</details>

---

## Visual Configuration & Turnkey Export (`DPCK Studio`)

Start from an empty configuration, an existing `.config` or an example. Inspect the dependency tree from
L3 to L1, then replace the selection or add just the missing modules. Export to TI CCS, Xilinx Vitis,
STM32 or host CMake. When updating a project, Studio refreshes `dpck/` and build manifests and keeps
application code in `src/`.

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/workflow-export-dark.svg">
    <img alt="DPCK Studio Zero-CLI Configuration and Export Workflow" src="docs/assets/workflow-export-light.svg" width="100%">
  </picture>
</p>

**DPCK Studio 2.0 · F28377S full-bridge LLC**

Select the example and use the first button below the dependency tree to configure all 14 required modules. Use the second button to keep your current selections and add only missing dependencies.

[![DPCK Studio 2.0 · F28377S full-bridge LLC](docs/assets/studio-main.png)](docs/assets/studio-main.png)

[View the Kconfig module selector](docs/assets/studio-guiconfig.png)

---

## Verified Performance & Target Platforms

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/benchmark-speedup-dark.svg">
    <img alt="DPCK Inline POLY Benchmark Speedup and Zynq-7020 Real Hardware Qualification" src="docs/assets/benchmark-speedup-light.svg" width="100%">
  </picture>
</p>

| Target Platform | Toolchain / Environment | Status | Verified Evidence |
|---|---|---|---|
| **Xilinx Zynq-7020 Board (v1.0.0, PS-only)** | Vitis 2021.1 ARM GCC 10.2 (Cortex-A9 VFPv3, 666.7 MHz) | **168/168 PASS** | PI `39.09 ns`, FOC `540.71 ns`, 20 kHz timer test with 0 overruns in 1M interrupts, dual-core DDR contention PASS ([report](docs/verification/zynq7020_ps_board.md)) |
| **Linux Host (GCC 13 / Clang 18)** | `-Werror`, `cppcheck`, `gcov` coverage, ASan/UBSan, FP traps | [CI](https://github.com/mcoder-lab/DPCK/actions/workflows/ci.yml) | Host configuration matrix, non-ideal SIL, `f64` mirror & random Kconfig fuzzing |
| **Windows Host (MSVC 2022)** | MSVC `/std:c11 /W4 /WX /fp:strict` | [CI](https://github.com/mcoder-lab/DPCK/actions/workflows/ci.yml) | Zero-warning strict C99/C11 build + full host CTest |
| **Zynq-7000 Bare-Metal (QEMU)** | `arm-none-eabi-gcc` + `qemu-system-arm` | [CI](https://github.com/mcoder-lab/DPCK/actions/workflows/ci.yml) | CPU0/CPU1 static archives (`data=0, bss=0`) + QEMU PIL suites |
| **ARM Cortex-M (STM32G4/F4/H7)** | `arm-none-eabi-gcc` (M4F FPv4-SP & M7F FPv5-D16) | [CI](https://github.com/mcoder-lab/DPCK/actions/workflows/ci.yml) | M4F (`f32`) & M7F (`f32+f64`) archives + Studio STM32 export verify |
| **TI TMS320F28377S (C28x + CLA1)** | TI C2000 CGT `25.11.1.LTS` (`--emit_warnings_as_errors`) | [CI](https://github.com/mcoder-lab/DPCK/actions/workflows/ci.yml) | CPU + CLA1 archives, RAM PIL & self-contained CCS 12.8.0 `.projectspec` |

> [!IMPORTANT]
> **Engineering Safety Notice**
> DPCK computes control commands and software-level `pwm_enable` / fault flags only. Zynq-7020 verification above is a **PS-only software board qualification** (real Cortex-A9, DDR/Cache, PS timer interrupts, and synthetic plant models) and **does not cover real ADC/PL/PWM peripherals, physical motors, or high-voltage power stages**. Never energize high-voltage hardware based solely on software/SIL/PS-only results; independent hardware protection (Trip Zone comparators, gate-driver dead-time, isolation, grid compliance, formal WCET, and MISRA sign-off) is mandatory.

---

## Configuration and porting

After installing the Python requirements above, Windows users can launch `DPCK_Studio.bat`.
Alternatively, start Studio from the repository root. Keep the same shell for the offline design example.

**PowerShell**

```powershell
$env:PYTHONPATH = "tools"
python -m dpck_tools.studio
```

**Bash**

```sh
export PYTHONPATH=tools
python -m dpck_tools.studio
```

### Cross-compilation

Choose a target for toolchain setup, SDK paths and build commands.

- [STM32G4 / F4 / H7](docs/porting/cortex_m.md) · Cortex-M4F and M7F profiles
- [Zynq-7000](docs/porting/zynq7000.md) · Cortex-A9 dual-core builds and QEMU tests
- [TI F28377S](docs/porting/f2837xs.md) · C2000 CGT, C2000Ware and CLA1

### Run a PI controller

```c
#include "dpck.h"
#include <stdio.h>

int main(void)
{
    const dpc_pi_cfg_f32_t cfg = {
        .kp = 0.5f, .ki = 200.0f, .ts = 0.0001f,
        .out_min = -1.0f, .out_max = 1.0f
    };
    dpc_pi_f32_t pi;
    if (dpc_pi_init_f32(&pi, &cfg) != DPC_OK)
    {
        return 1;
    }
    const dpc_f32_t error = 1.0f - 0.5f;
    printf("%.3f\n", (double)dpc_pi_run_f32(&pi, error));
    return 0;
}
```

Link with `dpck::dpck` in a build with `MOD_PI` enabled. The first step prints `0.260`.
In firmware, initialize once, update the error every 100 µs and keep printing outside the interrupt.
To generate a 2P2Z configuration, run this in the shell where you set `PYTHONPATH`.

```sh
python -m dpck_tools.design --kind 2p2z --name buck_vloop --fs 100000 --fc 400 --boost 60 --gain-db -33.6
```

---

## Documentation

- **Online Documentation Site**: [https://mcoder-lab.github.io/DPCK/](https://mcoder-lab.github.io/DPCK/) · [Local Index](docs/index.md)
- **User Manual**: [Architecture](docs/manual/01_architecture.md) · [Module Catalog](docs/manual/02_modules_catalog.md) · [Configuration & Integration](docs/manual/03_configuration_and_integration.md) · [C Examples](docs/manual/04_usage_examples.md) · [IDE Examples & Debug Tools](docs/manual/05_examples_and_debug_tools.md) · [L1/L2 Reference](docs/manual/06_l1_l2_algorithm_reference.md) · [L3 Applications](docs/manual/07_l3_application_reference.md) · [Benchmarks](docs/manual/08_performance_benchmarks.md)
- **Porting & Verification**: [ARM Cortex-M (STM32) Porting](docs/porting/cortex_m.md) · [Zynq-7000 Porting](docs/porting/zynq7000.md) · [TI F28377S Porting](docs/porting/f2837xs.md) · [Zynq-7020 Board Report](docs/verification/zynq7020_ps_board.md) · [Offline Design & Python Bindings](docs/verification/design_and_bindings.md) · [MISRA Deviations](docs/verification/misra_deviations.md)
- **Engineering Specs & Policy**: [Engineering Decisions](docs/spec/DPCK_Decisions.md) · [Coding Standard](docs/spec/DPCK_Coding_Standard.md) · [Kconfig Design](docs/spec/DPCK_Kconfig.md) · [Security Policy](SECURITY.md) · [Changelog](CHANGELOG.md)

---

## Contributing & License

Contributions, bug reports, and new platform ports are welcome! Please read [CONTRIBUTING.md](CONTRIBUTING.md) before opening a Pull Request.

- **Issues & Discussions**: [GitHub Issues](https://github.com/mcoder-lab/DPCK/issues)
- **Security Reports**: See [SECURITY.md](SECURITY.md)

Licensed under the [Apache License 2.0](LICENSE). See [NOTICE](NOTICE) for attribution details.
