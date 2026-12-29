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

[Quick start](#quick-start) · [Maintenance and adoption](#maintenance-and-adoption) · [Releases](https://github.com/mcoder-lab/DPCK/releases)

</div>

---

## Why DPCK?

Digital power converters (DC-DC, PFC, inverters, grid-forming PCS) and motor drives (PMSM FOC, industrial servo, BLDC) share the same core control mathematics — discrete compensators, grid PLLs, sliding-mode/flux observers, space-vector modulators, and fault latches — yet firmware teams repeatedly rewrite them when moving across MCUs, DSPs, and SoCs.

**DPCK** packages verified power-conversion and motor-control algorithms into **hardware-independent, zero-allocation C99 source code** that builds identically across **PC simulation**, **TI TMS320F2837x (C28x + TMU0 + CLA1)**, **Xilinx Zynq-7000 (ARM Cortex-A9)**, and **ARM Cortex-M (STM32G4 / F4 / H7)** — trimmed to the exact modules your firmware needs from a single Kconfig source of truth.

| Capability | DPCK | Vendor SDKs *(TI / ST / NXP)* | Generic DSP Libs *(CMSIS-DSP)* |
|---|---|---|---|
| **Silicon Portability** | Pure C99, zero peripheral register coupling | Tightly tied to one silicon family | ARM Cortex-M/A focused |
| **Domain Coverage** | **20 power/energy + 8 motor/servo apps + 82 L1/L2 blocks** | Split across separate SDKs per domain | Math/DSP primitives only |
| **Real-Time Contract** | Zero `malloc`, fixed-size reentrant structs, init/ISR split | Varies across reference demos | Low-level operators |
| **Precision & Math** | `f32` primary, 78 mirrored `f64`, Q15/Q31 cores, inline `POLY` / `TMU0` | Target-specific IQmath / TMU | `f32` / `f64` / Q15 / Q31 |
| **Visual Config & Export** | Kconfig SSOT + **DPCK Studio** → CCS / Vitis / STM32 / CMake (UTF-8) | Vendor IDE / SysConfig only | Manual file selection |

---

## Maintenance and adoption

**Check numerical accuracy on your compiler.** After configuring the host build below, run
`cmake --build build/host --config Release --target check_numerics`.
The [verification guide](docs/verification/numerics.md) explains the reference values and tolerances
for interpolation, moving averages after large pulses, RMS recovery after a pulse, variance on a large DC offset and
bidirectional energy metering. The full build runs 15,992,346 checks per precision.
Each precision gets a JSON report with sample counts, maximum absolute error and failures.
For near-cancelling power flows, the [energy error budget](docs/verification/numerics.md#energy-error-budget)
separates period quantization, product rounding, accumulation drift and final readout error.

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

No long CMake flags or manual source-file wrangling required. **DPCK Studio** offers a clean dual-pane Workbench starting from a **zero-module clean platform baseline** (with one-click **Clear Config**, `.config` import, and Kconfig `guiconfig` customization), **42 real C99 framework examples** in `examples/` (including **8 board-ready power projects for TI F28377S and Xilinx Zynq-7000** + 30 unified cross-platform topology apps + 4 host simulation suites), a **recursive full-layer L3 → L2 → L1 dependency tree** with one-click clean apply or missing-dep fill, **path-traversal-hardened lossless in-place project updates** (refreshes `dpck/` & build manifests while preserving all user `src/` code), and UTF-8 IDE exporters for TI CCS, Xilinx Vitis, and STM32CubeIDE.

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/workflow-export-dark.svg">
    <img alt="DPCK Studio Zero-CLI Configuration and Export Workflow" src="docs/assets/workflow-export-light.svg" width="100%">
  </picture>
</p>

<table align="center">
  <tr>
    <td align="center" width="52%">
      <img src="docs/assets/studio-main.png" alt="DPCK Studio Main Window" width="100%"/>
      <br/>
      <sub><b>DPCK Studio</b> — 3-step target selection, live module summary &amp; turnkey export</sub>
    </td>
    <td align="center" width="48%">
      <img src="docs/assets/studio-guiconfig.png" alt="Kconfig guiconfig Visual Configurator" width="100%"/>
      <br/>
      <sub><b>Kconfig <code>guiconfig</code></b> — Visual module tree with automatic dependency resolution</sub>
    </td>
  </tr>
</table>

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
| **Xilinx Zynq-7020 Board (PS-only)** | Vitis 2021.1 ARM GCC 10.2 (Cortex-A9 VFPv3, 666.7 MHz) | **168/168 PASS** | PI `39.09 ns`, FOC `540.71 ns`, 20 kHz 1M-ISR soak with 0 overruns, dual-core DDR contention PASS ([report](docs/verification/zynq7020_ps_board.md)) |
| **Linux Host (GCC 13 / Clang 18)** | `-Werror`, `cppcheck`, `gcov` coverage, ASan/UBSan, FP traps | **CI PASS** | Full 121-module matrix, non-ideal SIL, `f64` mirror & random Kconfig fuzzing |
| **Windows Host (GCC & MSVC 2022)** | MinGW GCC / MSVC `/std:c11 /W4 /WX /fp:strict` | **CI PASS** | Zero-warning strict C99/C11 build + full host CTest |
| **Zynq-7000 Bare-Metal (QEMU)** | `arm-none-eabi-gcc` + `qemu-system-arm` | **CI PASS** | CPU0/CPU1 static archives (`data=0, bss=0`) + QEMU PIL suites |
| **ARM Cortex-M (STM32G4/F4/H7)** | `arm-none-eabi-gcc` (M4F FPv4-SP & M7F FPv5-D16) | **CI PASS** | Full 121-module M4F (`f32`) & M7F (`f32+f64`) archives + Studio STM32 export verify |
| **TI TMS320F28377S (C28x + CLA1)** | TI C2000 CGT `25.11.1.LTS` (`--emit_warnings_as_errors`) | **CI PASS** | CPU + CLA1 archives, RAM PIL & self-contained CCS 12.8.0 `.projectspec` |

> [!IMPORTANT]
> **Engineering Safety Notice**
> DPCK computes control commands and software-level `pwm_enable` / fault flags only. Zynq-7020 verification above is a **PS-only software board qualification** (real Cortex-A9, DDR/Cache, PS timer interrupts, and synthetic plant models) and **does not cover real ADC/PL/PWM peripherals, physical motors, or high-voltage power stages**. Never energize high-voltage hardware based solely on software/SIL/PS-only results; independent hardware protection (Trip Zone comparators, gate-driver dead-time, isolation, grid compliance, formal WCET, and MISRA sign-off) is mandatory.

---

## Quick Start

### 1. Launch DPCK Studio (Zero CLI — Recommended)

Requires **Python 3.10+**:

```sh
python -m pip install -r tools/requirements.txt
```

- **Windows**: Double-click **`DPCK_Studio.bat`** in the repository root.
- **Linux / macOS / PowerShell**:
  ```sh
  PYTHONPATH=tools python -m dpck_tools.studio
  ```

Export directly to a self-contained **TI CCS 12.x `.projectspec`**, a ready-to-open **Xilinx Vitis Workspace** (with `open_in_vitis.bat`), an **ARM Cortex-M / STM32 package** (CubeIDE / CMake / Keil / IAR), a **standalone Host CMake project**, or a cropped generic library bundle.

### 2. Build & Test via CMake

Requires **CMake 3.20+** and a C99 compiler:

```sh
# Host build & CTest suite
cmake -S . -B build/host -DCMAKE_BUILD_TYPE=Release -DDPC_DEFCONFIG=host_all_defconfig
cmake --build build/host --config Release
ctest --test-dir build/host -C Release --output-on-failure --no-tests=error

# Cross-compile for ARM Cortex-M4F (STM32G4 / F4) or Cortex-M7F (STM32H7)
cmake -S . -B build/stm32g4 -DCMAKE_BUILD_TYPE=Release \
  -DDPC_DEFCONFIG=cortex_m4f_all_defconfig \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/arm-cortex-m4f-none-eabi.cmake
cmake --build build/stm32g4

# Cross-compile for Xilinx Zynq-7000 (Cortex-A9 + QEMU PIL)
cmake -S . -B build/zynq-cpu0 -DCMAKE_BUILD_TYPE=Release \
  -DDPC_DEFCONFIG=zynq7000_cpu0_all_defconfig \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/arm-cortex-a9-none-eabi.cmake
cmake --build build/zynq-cpu0
ctest --test-dir build/zynq-cpu0 -V --no-tests=error

# Cross-compile for TI TMS320F28377S (C28x + TMU0 + CLA1)
cmake -S . -B build/f2837xs -DDPC_DEFCONFIG=f2837xs_all_defconfig
cmake --build build/f2837xs
```

### 3. Minimal C99 Example & Offline Design

```c
#include "dpck.h"

static dpc_pi_f32_t s_current_pi;

void control_init(void)
{
    const dpc_pi_cfg_f32_t cfg = {
        .kp      = 0.5f,
        .ki      = 200.0f,
        .ts      = 1.0e-4f, /* 10 kHz fast loop */
        .out_min = -1.0f,
        .out_max =  1.0f,
    };
    if (dpc_pi_init_f32(&s_current_pi, &cfg) != DPC_OK) {
        /* Handle invalid configuration */
    }
}

/* Deterministic ISR fast path: zero malloc, zero division, conditional anti-windup */
dpc_f32_t control_isr_step(dpc_f32_t i_ref, dpc_f32_t i_meas)
{
    return dpc_pi_run_f32(&s_current_pi, i_ref - i_meas);
}
```

Synthesize a Type II (`2P2Z`) compensator in pure Python and emit C99 config structs:

```sh
PYTHONPATH=tools python -m dpck_tools.design type2 \
  --fs 100000 --fc 2000 --pm 55 --gain-db -20 --phase-deg -140 --emit-c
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
