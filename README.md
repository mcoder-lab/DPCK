<div align="center">

# DPCK — Digital Power Conversion Kit

**Vendor-independent, deterministic C99 real-time control library for digital power electronics and motor drives.**

[![CI](https://github.com/mcoder-lab/DPCK/actions/workflows/ci.yml/badge.svg)](https://github.com/mcoder-lab/DPCK/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/mcoder-lab/DPCK?include_prereleases&sort=semver)](https://github.com/mcoder-lab/DPCK/releases)
[![License](https://img.shields.io/badge/license-Apache--2.0-blue.svg)](LICENSE)
[![Standard](https://img.shields.io/badge/C-99%20%7C%20MISRA%20C%3A2012%20target-00599C.svg)](docs/verification/misra_deviations.md)
[![Targets](https://img.shields.io/badge/targets-TI%20F2837x%20%7C%20Zynq--7000%20%7C%20Host-2ea44f.svg)](#target-platforms--verification)

**English** · [简体中文](README.zh-CN.md)

</div>

---

## Why DPCK?

Digital power converters (DC-DC, PFC, inverters, PCS) and motor drives (PMSM FOC, industrial servo, BLDC) share the same core mathematics — discrete compensators, grid PLLs, flux/sliding-mode observers, space-vector modulators, and fault latches — yet production firmware teams are repeatedly forced to rewrite them when moving between MCUs, DSPs, and SoCs.

**DPCK** turns verified power-conversion and motor-control algorithms into **hardware-independent, zero-allocation C99 source code** that builds identically across **PC simulation**, **Xilinx Zynq-7000 (ARM Cortex-A9)**, and **TI TMS320F2837x (C28x + TMU0 + CLA1)** — trimmed down to the exact modules you need via a single Kconfig source of truth.

| Capability | DPCK | Vendor Power/Motor SDKs *(TI / ST / NXP)* | Generic DSP Libraries *(CMSIS-DSP)* |
|---|---|---|---|
| **Silicon Portability** | Pure C99, zero peripheral register coupling | Tightly coupled to one silicon family | ARM Cortex-M/A focused |
| **Domain Coverage** | **16 power/energy topologies + 8 motor/servo apps + 82 L1/L2 blocks** | Split across separate SDKs per domain | Math/DSP primitives only |
| **Memory & Real-Time** | Zero `malloc`, fixed-size structs, init/ISR split | Varies across examples | Low-level primitives |
| **Precision & Backends** | `f32` primary, 78 mirrored `f64`, Q15/Q31 cores, inline `POLY` / `TMU0` | Target-specific IQmath / TMU | `f32` / `f64` / Q15 / Q31 |
| **Project Configuration** | Kconfig + `modules.json` SSOT + **DPCK Studio** GUI exporter | Vendor IDE / SysConfig only | Manual file selection |

---

## Key Features

- **117 Modular, Kconfig-Selectable Components** — 24 L1 math/DSP modules, 58 L2 controllers/observers/modulators/protection blocks, 33 L3 runtime frameworks and complete converter/motor applications, plus 2 TI C28x CLA1 accelerated kernels.
- **Hard Real-Time Determinism** — Zero dynamic allocation, zero hidden mutable global state, multi-instance reentrant structs, bounded fast-loop execution (`*_run_*` / `*_fast_step_*`), and bumpless online gain updates (`*_update_cfg_*`).
- **Multi-Precision & Hardware-Aware Math** — `f32` primary source with **78 auto-mirrored `f64`** modules, **3 zero-float Q15/Q31** fixed-point cores (`dpc_qmath`, `dpc_pi_q31`, `dpc_svpwm_q15`), and inline polynomial (`POLY`) / TI `TMU0` / ARM `VFPv3` math backends.
- **Turnkey Visual Configurator & Exporter (`DPCK Studio`)** — Zero-CLI desktop tool (`DPCK_Studio.bat`) that launches `guiconfig` and exports self-contained **TI CCS 12.x (`.projectspec`)**, **Xilinx Vitis workspaces**, **standalone CMake**, or cropped source bundles with zero external repo dependencies.
- **Offline Design & Live Debug Tooling** — Pure Python Type II / III / PI / PR / Notch compensator synthesizer (`dpck_tools.design`), live Python `ctypes` co-simulation (`bindings/python/`), and binary frame decoder for Scope waveforms & FRA Bode plots (`dpck_tools.debug`).

---

## Architecture

DPCK enforces a strict unidirectional **L0 → L1 → L2 → L3** dependency hierarchy (verified automatically by `tools/ci/check_tree.py`). All compiler and silicon differences are isolated inside `L0` and `port/`.

```mermaid
flowchart TB
    L3["L3 · Frameworks & Applications (33 modules)<br/>FSM · RateDiv · ParamShadow · Seq · Scope · 16 Power/Energy · 8 Motor/Servo"]
    L2["L2 · Control & Power Electronics (58 modules, f32/f64 + Q15/Q31)<br/>PI/PID/2P2Z/3P3Z/PR/Notch/ADRC/SMC · PLL/SMO/Flux/EKF/FRA · SVPWM/SPWM/DPWM/SPS/EPS/PFM · RMS/THD/I²t/Fault"]
    L1["L1 · Core Math & DSP (24 modules, f32/f64 + Q15/Q31)<br/>Trig · FastMath · 1D/2D LUT · Matrix · Poly · Welford Stat · Clarke/Park · Biquad · FIR · Goertzel/SDFT · SymComp"]
    L0["L0 · Core ABI & Platform Port (include/L0/core, port/)<br/>Fixed-width types · Non-finite/denormal guards · Inline POLY / TMU0 / VFPv3 / libm · Memory barriers · Config SHA-256"]

    L3 --> L2 --> L1 --> L0
```

| Layer | Directory | Highlights |
|---|---|---|
| **L0 Core & Port** | `include/L0/core/` · `port/` | Unified `dpc_f32_t` / `dpc_f64_t` / `dpc_q15_t` / `dpc_q31_t` ABI, non-finite & denormal protection, RAMFUNC/FASTDATA section macros, memory barriers, version & Kconfig SHA-256 hash |
| **L1 Math & DSP** | `include/L1/{math,dsp}/` | Angle wrapping, inline `sincos`, 1D/2D interpolation, 3×3 matrix, Horner polynomials, Welford stats, Q15/Q31 fixed-point math; Clarke/Park, LPF1/HPF1, DF2T Biquad, FIR, moving average, median, Goertzel, SDFT, symmetrical components |
| **L2 Control & PE** | `include/L2/{ctrl,pe}/` | PI / PI-Q31 / 2DOF PID / 2P2Z / 3P3Z / PR / Notch (with bumpless `update_cfg`) / Repetitive / ADRC / SMC / Deadbeat / Ramp / S-Curve / SoftStart; SOGI/SRF/DSOGI/DDSRF-PLL, ATO, SMO, Flux, EKF, DOB, FRA; SVPWM/Q15, SPWM, DPWM, THI, Overmod, Deadtime Comp, SPS/EPS, PFM, Interleave, Burst, Dither; ADC Cal, RMS, Power, Energy, THD, NTC, I²t, Threshold, Fault Latch |
| **L3 Applications** | `include/L3/app/` | **Common**: FSM, RateDiv, ParamShadow, Seq, Scope, AppCommon · **DC-DC**: Buck, Interleaved Buck, FSBB, PSFB, DAB (SPS/EPS), LLC · **PFC**: Boost, Totem-Pole, 3-Level Vienna · **DC-AC**: 1-Ph Inverter, 3-Ph Grid-Tie, Grid-Forming VSG PCS · **Energy**: MPPT, Charger, Bidir DC-DC · **Motor & Servo**: Encoder/Hall/SMO/MTPA+FW/HFI FOC, 3-Loop Servo, 6-Step BLDC, Parameter ID |

---

## Quick Start

### Option A: Visual Configuration & One-Click Export (Recommended)

Requires **Python 3.10+**. Install Python dependencies once, then launch **DPCK Studio**:

```sh
python -m pip install -r tools/requirements.txt
```

- **Windows**: Double-click **`DPCK_Studio.bat`** in the repository root (no console window).
- **CLI (Linux / macOS / PowerShell)**:
  ```sh
  PYTHONPATH=tools python -m dpck_tools.studio
  ```

In three steps — **(1) Pick target chip & preset → (2) Customize modules via `guiconfig` → (3) Click Export** — DPCK Studio generates:
- Self-contained **TI CCS 12.x** project (`.projectspec` with `action="copy"`, zero C2000Ware dependency, optional `cl2000` build verification)
- Ready-to-open **Xilinx Vitis Workspace** (invokes local `xsct` + `.xsa` with auto-build and `open_in_vitis.bat`) or **portable Vitis source bundle**
- Standalone **PC CMake project** or **cropped generic source package**

### Option B: Build & Test via CMake

Requires **CMake 3.20+** and a C99 compiler (GCC, Clang, MSVC, `arm-none-eabi-gcc`, or TI `cl2000`).

```sh
# Host build & CTest suite
cmake -S . -B build/host -DCMAKE_BUILD_TYPE=Release -DDPC_DEFCONFIG=host_m3_defconfig
cmake --build build/host --config Release
ctest --test-dir build/host -C Release --output-on-failure --no-tests=error

# Cross-compile for Xilinx Zynq-7000 (Cortex-A9 + QEMU PIL)
cmake -S . -B build/zynq-cpu0 -DCMAKE_BUILD_TYPE=Release \
  -DDPC_DEFCONFIG=zynq7000_cpu0_m3_defconfig \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/arm-cortex-a9-none-eabi.cmake
cmake --build build/zynq-cpu0
ctest --test-dir build/zynq-cpu0 -V --no-tests=error

# Cross-compile for TI TMS320F28377S (C28x + TMU0 + CLA1)
cmake -S . -B build/f2837xs -DDPC_DEFCONFIG=f2837xs_m3_defconfig
cmake --build build/f2837xs
```

### Minimal C99 Example

Add `include/` and `<build>/generated/` to your include paths and `#include "dpck.h"`:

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

### Offline Compensator Design (Pure Python)

Synthesize a Type II (`2P2Z`) voltage-mode Buck compensator and emit ready-to-paste C99 struct code:

```sh
PYTHONPATH=tools python -m dpck_tools.design type2 \
  --fs 100000 --fc 2000 --pm 55 --gain-db -20 --phase-deg -140 --emit-c
```

---

## Verified Performance & Target Platforms

### Target Verification Matrix (`v1.5.0`)

| Target Platform | Toolchain / Environment | Status | Verified Evidence |
|---|---|---|---|
| **Xilinx Zynq-7020 Board (PS-only)** | Vitis 2021.1 ARM GCC 10.2 (Cortex-A9 hard-float VFPv3, 666.7 MHz) | **168/168 PASS** | PI `39.09 ns`, FOC `540.71 ns`, 20 kHz 1,000,000-interrupt soak with 0 overruns, dual-core DDR contention PASS ([board report](docs/verification/zynq7020_ps_board.md)) |
| **Linux Host (GCC 13 / Clang 18)** | `-Werror`, `cppcheck`, `gcov` coverage, ASan/UBSan, FP traps | **CI PASS** | Full 117-module matrix, non-ideal SIL, `f64` mirror & Kconfig fuzzing |
| **Windows Host (GCC & MSVC 2022)** | MinGW GCC / MSVC `/std:c11 /W4 /WX /fp:strict` | **CI PASS** | Zero-warning strict C99/C11 build + 109/109 host CTest |
| **Zynq-7000 Bare-Metal (QEMU)** | `arm-none-eabi-gcc` + `qemu-system-arm` | **CI PASS** | CPU0 & CPU1 static archives (`data=0, bss=0`) + QEMU PIL suites |
| **TI TMS320F28377S (C28x + CLA1)** | TI C2000 CGT `25.11.1.LTS` (`--emit_warnings_as_errors`) | **CI PASS** | Full CPU + CLA1 archives, RAM PIL & self-contained CCS 12.8.0 `.projectspec` |

### Selected Hot-Path Benchmarks (`-O2`, Host x86_64 Reference)

Measured by `benchmark/bench_all_modules.c` (1M-iteration mean; see full 23-module table in [docs/manual/08_performance_benchmarks.md](docs/manual/08_performance_benchmarks.md)):

| Module | Entry Point | `libm` (ns) | Inline `POLY` (ns) | Speedup |
|---|---|---:|---:|---:|
| Trig `f32` | `dpc_trig_sincos_f32` | 90.20 | **2.60** | **34.7×** |
| SOGI-PLL `f32` | `dpc_sogi_pll_run_f32` | 94.00 | **5.00** | **18.8×** |
| SRF-PLL `f32` | `dpc_srf_pll_run_f32` | 98.50 | **8.50** | **11.6×** |
| SMO Observer `f32` | `dpc_smo_run_f32` | 97.50 | **13.50** | **7.2×** |
| Vienna PFC 3-Level | `dpc_vienna_pfc_fast_step_f32` | 102.00 | **20.00** | **5.1×** |
| PMSM FOC `f32` | `dpc_mc_foc_fast_step_f32` | 79.00 | **24.00** | **3.3×** |
| PI Controller `f32` / `Q31` | `dpc_pi_run_f32` / `dpc_pi_run_q31` | 0.60 / 2.40 | **0.40 / 2.20** | 1.5× / 1.1× |

> **Engineering Safety Notice**
> DPCK computes control commands and software-level `pwm_enable` / fault flags only. Zynq-7020 verification above is a **PS-only software board qualification** (real Cortex-A9, DDR/Cache, PS timer interrupts, and synthetic plant models) and **does not cover real ADC/PL/PWM peripherals, physical motors, or high-voltage power stages**. Never energize high-voltage hardware based solely on software/SIL/PS-only tests; independent hardware protection (Trip Zone comparators, gate-driver dead-time, isolation, grid compliance, formal WCET, and MISRA sign-off) is mandatory.

---

## Documentation

- **Documentation Hub**: [docs/INDEX.md](docs/INDEX.md)
- **User Manual**: [Architecture](docs/manual/01_architecture.md) · [Module Catalog](docs/manual/02_modules_catalog.md) · [Configuration & Integration](docs/manual/03_configuration_and_integration.md) · [C Usage Examples](docs/manual/04_usage_examples.md) · [Examples & Debug Tools](docs/manual/05_examples_and_debug_tools.md) · [L1/L2 Reference](docs/manual/06_l1_l2_algorithm_reference.md) · [L3 Applications](docs/manual/07_l3_application_reference.md) · [Benchmarks](docs/manual/08_performance_benchmarks.md)
- **Porting & Verification**: [Zynq-7000 Porting](docs/porting/zynq7000.md) · [TI F28377S Porting](docs/porting/f2837xs.md) · [Zynq-7020 Board Report](docs/verification/zynq7020_ps_board.md) · [Offline Design & Python Bindings](docs/verification/design_and_bindings.md) · [MISRA Deviations](docs/verification/misra_deviations.md)
- **Maintainer Specs & Roadmap**: [Engineering Decisions](docs/spec/DPCK_Decisions.md) · [Coding Standard](docs/spec/DPCK_Coding_Standard.md) · [Development Roadmap](docs/development/l0_l2_roadmap.md) · [Changelog](CHANGELOG.md)

---

## Contributing & License

Contributions are welcome! Please read [CONTRIBUTING.md](CONTRIBUTING.md) before opening a Pull Request, and run the local static/style/precision/unit gates before pushing.

Licensed under the [Apache License 2.0](LICENSE). See [NOTICE](NOTICE) for attribution details.
