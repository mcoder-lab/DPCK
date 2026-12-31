<div align="center">

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/assets/banner-dark.svg">
  <img alt="DPCK — Digital Power Conversion Kit" src="docs/assets/banner-light.svg" width="100%">
</picture>

[![CI](https://github.com/mcoder-lab/DPCK/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/mcoder-lab/DPCK/actions/workflows/ci.yml)
[![Docs](https://img.shields.io/badge/docs-GitHub%20Pages-009688.svg)](https://mcoder-lab.github.io/DPCK/)
[![Release](https://img.shields.io/github/v/release/mcoder-lab/DPCK?sort=semver)](https://github.com/mcoder-lab/DPCK/releases)
[![License](https://img.shields.io/badge/license-Apache--2.0-blue.svg)](LICENSE)
[![Standard](https://img.shields.io/badge/C-99%20%7C%20MISRA%20C%3A2012%20target-00599C.svg)](docs/verification/misra_deviations.md)
[![Targets](https://img.shields.io/badge/targets-F28377S%20%7C%20Zynq--7000%20%7C%20STM32%20Cortex--M%20%7C%20Host-2ea44f.svg)](#verified-performance--target-platforms)

**English** · [简体中文](README.zh-CN.md)

</div>

---

## Why DPCK?

From buck converters and grid inverters to PMSM drives, control systems share compensators, observers, modulation and fault handling. If you rewrite the controller each time you change chips, a shift in the waveform is harder to trace. Did the algorithm change, or did the sampling and PWM timing change?

**DPCK lets you test and ship the same C99 control code.** Your application supplies samples and schedules each step. The controller keeps its state in caller-owned memory and returns commands for your drivers. Select a single PI loop or a complete application with Kconfig, then build for **TI C2000, STM32 Cortex-M, Zynq-7000 or a PC**.

**DPCK 2.1.0** · [125 modules](docs/manual/02_modules_catalog.md) · [43 examples](examples/catalog.json) · [Virtual power lab](#virtual-power-lab) · [Numerical results](#numerical-results) · [Quick start](#quick-start)

| Capability | DPCK | Vendor SDKs · [TI](https://www.ti.com/tool/C2000WARE-DIGITALPOWER-SDK) / [ST](https://www.st.com/en/embedded-software/x-cube-mcsdk.html) / [NXP](https://mcuxpresso.nxp.com/mcuxsdk/latest/introduction/README.html) | DSP library · [CMSIS-DSP](https://github.com/ARM-software/CMSIS-DSP) |
|---|---|---|---|
| **Portability** | One C99 controller across MCUs, DSPs, SoCs and host simulation | Device drivers and board examples for each family | Kernels optimized for Arm Cortex-M and Cortex-A |
| **Coverage** | 21 power and energy applications, 8 motor and servo applications, 83 L1/L2 blocks | TI digital power, STM32 motor control and NXP board support | Filtering, transforms, statistics and vector math |
| **Real-time use** | Caller-owned state, no heap in the loop, separate initialization and step calls | Peripheral setup, interrupts and board integration | State and buffers depend on the function |
| **Precision** | f32, 79 modules with f64 variants, Q15/Q31 kernels, POLY and TMU0 | Device-specific math libraries and accelerators | Floating-point and fixed-point kernels |
| **Workflow** | Studio → dependency selection → CCS, Vitis, STM32 or CMake | TI powerSUITE, ST Motor Control Workbench and vendor IDEs | Link selected routines into your build |

---

## Architecture

DPCK enforces a strict unidirectional **L3 → L2 → L1 → L0** dependency hierarchy verified automatically in CI (`tools/ci/check_tree.py`). All compiler, instruction-set, and silicon differences are isolated in `L0` and `port/`.

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/architecture-dark.svg">
    <img alt="DPCK Four-Layer Unidirectional Architecture" src="docs/assets/architecture-light.svg" width="100%">
  </picture>
</p>

**New in 2.1.0**: multi-phase programmable CV/CC interleaved synchronous Buck (`APP_BUCK_CVCC` & `CLA_MOD_BUCK_CVCC`), drift-free 3-point median + moving average filter (`MOD_GLITCH_MAVG`), non-intrusive zero-halt diagnostic mailbox (`MOD_DIAG_MAILBOX`), and a self-contained F28377S 50 kHz CLA1 reference board project. The 125 selectable modules comprise 25 in L1, 58 in L2, 39 in L3 and three CLA1 kernels.

<details>
<summary><strong>Explore all 125 Kconfig-selectable modules (L1 – L3 &amp; CLA1)</strong></summary>

| Layer | Directory | Modules & Highlights |
|---|---|---|
| **L0 Core & Port** | `include/L0/core/` · `port/` | Unified `dpc_f32_t` / `dpc_f64_t` / `dpc_q15_t` / `dpc_q31_t` ABI, non-finite & denormal protection, RAMFUNC/FASTDATA macros, memory barriers, inline `POLY`/`TMU0`/`VFPv3` backends, version & Kconfig SHA-256 |
| **L1 Math & DSP (25)** | `include/L1/{math,dsp}/` | Angle wrapping, inline `sincos`, fastmath, 1D/2D LUT, 3×3 matrix, Horner polynomials, Welford stats, Q15/Q31 fixed-point `dpc_qmath` · Clarke/Park, LPF1/HPF1, DF2T Biquad, FIR, moving average, **glitch-rejecting median+mavg**, median, diff, integrator, Goertzel, SDFT, symmetrical components, 1D Kalman |
| **L2 Control & PE (58)** | `include/L2/{ctrl,pe}/` | PI / PI-Q31 / 2DOF PID / 2P2Z / 3P3Z / PR / Notch (all with bumpless online `update_cfg`) / Repetitive / ADRC / SMC / Deadbeat / FF / GainSched / Ramp / S-Curve / SoftStart / SineGen · SRF/SOGI/DSOGI/DDSRF-PLL, SOGI-FLL, ATO, SMO, Flux, EKF, Luenberger, DOB, FRA, RelayTune · SVPWM/Q15, SPWM, DPWM, THI, Overmod, Deadtime Comp, SPS/EPS, PFM, Interleave, Burst, MinPulse, Dither · ADC Cal, RMS, Power, Energy, THD, NTC, ZCD, I²t, Derate, Plausibility, Threshold, Fault Latch |
| **L3 Frameworks & Apps (39)** | `include/L3/app/` | **Common (7)** FSM, RateDiv, ParamShadow, Seq, Scope, **DiagMailbox**, AppCommon · **DC-DC (11)** Buck, Sync Boost, Interleaved Buck, **Programmable Multi-Phase CV/CC Buck**, FSBB, PSFB, DAB-SPS, DAB-EPS, Half-Bridge LLC, **Full-Bridge LLC (PFM+PSM+HB+SR)**, **Bidir CLLC (Dead-Dwell)** · **PFC / Rectifier (4)** Boost, Totem-Pole, 3-Level Vienna, **3-Ph Bidir AFE (SVPWM Regen)** · **DC-AC (3)** 1-Ph Inverter, 3-Ph Grid-Tie, Grid-Forming VSG PCS · **Energy (3)** MPPT, Battery Charger, Bidir DC-DC · **Motor & Servo (8+3)** Encoder/Hall/SMO/MTPA+FW/HFI FOC, 3-Loop Position Servo, 6-Step BLDC, Parameter ID, FOC Current Loop, Enc/Hall Sensors |
| **TI CLA1 Kernels (3)** | `include/L2/` · `include/L3/` | C28x CLA1 coprocessor kernels `CLA_MOD_PI`, `CLA_MOD_FOC_CURRENT` & `CLA_MOD_BUCK_CVCC` |

</details>

---

## Visual Configuration & Turnkey Export (`DPCK Studio`)

**DPCK Studio 2.1** combines example selection, Kconfig, build verification and project export. Choose a target, inspect the L3 → L2 → L1 dependency tree, then start with the example defaults or add missing modules to your current selection. The F28377S filter shows 35 entries, including the 3-phase CV/CC Buck and full-bridge LLC projects.

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/workflow-export-dark.svg">
    <img alt="DPCK Studio Zero-CLI Configuration and Export Workflow" src="docs/assets/workflow-export-light.svg" width="100%">
  </picture>
</p>

<table align="center">
  <tr>
    <td align="center" width="52%">
      <a href="docs/assets/studio-main.png"><img src="docs/assets/studio-main.png" alt="Studio · Full-bridge LLC with 14 dependencies" width="100%"></a>
      <br>
      <sub><b>Studio · Full-bridge LLC with 14 dependencies</b></sub>
    </td>
    <td align="center" width="48%">
      <a href="docs/assets/studio-guiconfig.png"><img src="docs/assets/studio-guiconfig.png" alt="guiconfig · DC–DC module selection" width="100%"></a>
      <br>
      <sub><b>guiconfig · DC–DC module selection</b></sub>
    </td>
  </tr>
</table>

Nine board examples cover F28377S and Zynq-7000. When updating an existing Studio project, the updater preserves application code under `src/` and refreshes the library and build lists. [Configuration and integration](docs/manual/03_configuration_and_integration.md) · [Examples and debug tools](docs/manual/05_examples_and_debug_tools.md)

<details>
<summary><strong>Browse runnable power, motor and scheduling examples</strong></summary>

| Application | Run on a PC | What to inspect |
|---|---|---|
| Motor drives | [PMSM dual-loop FOC](examples/host_foc_dual_loop/) · [Motor suite](examples/host_motor_suite/) | Speed and current traces, sensorless startup, field weakening and parameter identification |
| DC–DC converters | [Buck and FRA](examples/host_buck_sim/) · [Converter suite](examples/host_dcdc_suite/) | Prebiased startup, current sharing and phase shedding |
| Storage and solar | [Energy suite](examples/host_energy_suite/) | Charge sequencing, current reversal and MPPT |
| Grid converters | [PFC and inverters](examples/host_pfc_dcac_suite/) | Grid synchronization, low-voltage ride-through and grid-forming control |
| Real-time scheduling | [Common framework](examples/host_common_framework/) | State transitions, multi-rate control, parameter updates and triggered capture |

</details>

### Virtual power lab

**How much does a 12 V rail move when the input sags and the load rises?** At 10 ms the input drops from 48 to 43.2 V and the load changes from 2 to 1.6 Ω. Both recover at 20 ms. The two simulations use the same C 2P2Z implementation, 100 kHz sample rate, plant and ADC noise sequence. Only the coefficients change.

[![Simulated Buck output at both edges. The 1 kHz design reaches 10.42 and 13.77 V. The 2.5 kHz design reaches 10.90 and 13.18 V.](docs/assets/buck-comparison.svg)](docs/assets/buck-comparison.svg)

The Buck lab screens 96 candidates. Nine pass the reference step test and face 85 transient cases each. Four pass all constraints. Giving peak deviation eight times the weight reduces the worst excursion from **14.72% to 9.79%**, but also reduces the minimum phase margin and increases step overshoot.

| Tuning objective | Peak deviation | Min. phase margin | +0.1 V step overshoot |
|---|---:|---:|---:|
| Equal weights · 1 kHz | 14.72% | 67.57° | 15.86 mV |
| Peak deviation weight ×8 · 2.5 kHz | 9.79% | 31.85° | 27.78 mV |

Both designs target 80° nominal phase margin. Time zero marks each event. Both plots use the same worst case for voltage deviation (56.4 µH, 80 µF, 1.5 cycles of PWM delay). The table gives the worst value of each metric across all cases. [Model, limits and scoring](docs/verification/power_lab.md)

**Boost, bidirectional Buck/Boost and half-bridge LLC** each test nine PI gain pairs across nine component combinations by default. Review the worst trace before exporting the selected C configuration. The LLC envelope model cannot verify soft switching.

<table align="center">
  <tr>
    <td align="center" width="52%">
      <a href="docs/assets/studio-bode.png"><img src="docs/assets/studio-bode.png" alt="Buck · Bode plots and stability margins" width="100%"></a>
      <br>
      <sub><b>Buck · Bode plots and stability margins</b></sub>
    </td>
    <td align="center" width="48%">
      <a href="docs/assets/studio-llc.png"><img src="docs/assets/studio-llc.png" alt="Half-bridge LLC · PI tuning and waveforms" width="100%"></a>
      <br>
      <sub><b>Half-bridge LLC · PI tuning and waveforms</b></sub>
    </td>
  </tr>
</table>

---

## Verified Performance & Target Platforms

The left panel compares two math backends in DPCK 2.0.0 on Windows x86-64. The right panel shows the **v1.0.0 Zynq-7020 processor tests**. Host timings cannot predict the worst-case execution time of an interrupt on a target board.

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/benchmark-speedup-dark.svg">
    <img alt="DPCK Inline POLY Benchmark Speedup and Zynq-7020 Real Hardware Qualification" src="docs/assets/benchmark-speedup-light.svg" width="100%">
  </picture>
</p>

Both builds used GCC 8.1 and Release `-O3` with `host_all_defconfig`. Only the trigonometric backend changed. We alternated execution order across seven runs of [the benchmark](benchmark/bench_all_modules.c) and compared median times per call. [Raw results and iteration counts](docs/assets/benchmark-v2.0.0.csv)

| Target Platform | Toolchain / Environment | Status | Verified Evidence |
|---|---|---|---|
| **Xilinx Zynq-7020 Board (v1.0.0, PS only)** | Vitis 2021.1 ARM GCC 10.2 (Cortex-A9 VFPv3, 666.7 MHz) | **168/168 PASS** | PI `39.09 ns`, FOC `540.71 ns`, 20 kHz 1M-ISR soak with 0 overruns, dual-core DDR contention PASS ([report](docs/verification/zynq7020_ps_board.md)) |
| **Linux** | GCC 13 / Clang 18 | [CI](.github/workflows/ci.yml) | Coverage, ASan/UBSan, host tests and plant checks |
| **Windows** | MSVC 2022 | [CI](.github/workflows/ci.yml) | C/C++ build, numerical probes and Studio layout tests |
| **Zynq-7000** | Arm GCC / QEMU | [CI](.github/workflows/ci.yml) | CPU0 and CPU1 archives, Cortex-A9 tests in QEMU |
| **STM32G4 / F4 / H7** | Arm GCC · M4F / M7F | [CI](.github/workflows/ci.yml) | Cross-compilation and builds of Studio exports |
| **TI F28377S** | C2000 CGT · C28x / CLA1 | [CI](.github/workflows/ci.yml) | CPU and CLA1 libraries, CCS project and RAM test image |

> [!IMPORTANT]
> DPCK produces control commands and software fault flags. The Zynq-7020 tests used real hardware timers with synthetic ADC and PWM signals. Verify timing, sensing, gate drive and independent protection on your own hardware before energizing a power stage.

### Numerical results

The full host configuration runs **17,059,210 checks per precision** in `f32` and `f64`. The host tests in [Quick start](#quick-start) write `numerics-f32.json` and `numerics-f64.json`. [Test cases and tolerances](docs/verification/numerics.md) · [Performance methodology](docs/manual/08_performance_benchmarks.md)

| Single-precision workload | Recorded result | Engineering cost |
|---|---|---|
| [Bidirectional metering](docs/verification/numerics.md#energy-error-budget), one million pairs of +1000 W / −999 W at 1 ms | Product compensation reduced absolute net error from 0.07251 J to 0.000366 J | Extra arithmetic, same storage |
| [Irregular LUT](docs/verification/numerics.md#相邻区间查询), adjacent intervals in both directions | Median cached lookup fell from 19.4 ns to 4.8 ns on Windows x86-64, GCC 8.1 | One index per stream. The uncached API can win on large jumps |
| [Sliding RMS](docs/verification/numerics.md#强脉冲后的滑窗-rms), small signal after a large pulse | Out-of-tolerance readings fell from 129,024 to 0 in 131,072 checks | Constant-time updates, up to 64 squares summed per read |

---

## Quick Start

### 1. Launch DPCK Studio

Use the **2.1.0** source tree for Studio, the labs and the examples. For a packaged release, choose `dpck-v2.1.0-src.zip` from [Releases](https://github.com/mcoder-lab/DPCK/releases). The four platform ZIPs are for firmware integration. If you have the source, skip the first two commands. To upgrade from 1.x, replace M1/M2/M3 presets and review [Hall mapping, fault and PWM changes](CHANGELOG.md).

Use Python 3.10+ and Tk. The labs also need CMake 3.20+ and a native C compiler. With MSVC use Developer PowerShell.

```sh
git clone https://github.com/mcoder-lab/DPCK.git
cd DPCK
python -m pip install -r tools/requirements-lab.txt
```

On Windows, double-click **`DPCK_Studio.bat`**. For a terminal session, set `export PYTHONPATH=tools` in Bash or `$env:PYTHONPATH = "tools"` in PowerShell, then run `python -m dpck_tools.studio`. The user interface is in Chinese.

In **Buck 实验室 → 多目标整定**, run once at the defaults, then set **扰动偏差权重** to 8. To reproduce the plot from the terminal, keep `PYTHONPATH` set and choose new output directories.

```sh
python -m dpck_tools.lab --robust --out build/readme-buck
python -m dpck_tools.lab --robust --peak-weight 8 --out build/readme-peak
```

Inspect `tradeoffs.csv`, `stress-combined.csv` and `margins.csv`. The accepted design in `buck_lab.h` returns a duty **increment** to add to `buck_duty_bias`. Use **多拓扑实验室** for the three PI studies.

<details>
<summary>Run the other three labs or regenerate the plot</summary>

```sh
python -m dpck_tools.lab.power boost --out build/readme-boost
python -m dpck_tools.lab.power bidir --out build/readme-bidir
python -m dpck_tools.lab.power llc --out build/readme-llc
python tools/docs/plot_buck_readme.py build/readme-buck build/readme-peak --out build/buck-comparison.svg
```

</details>

### 2. Build & Test via CMake

If you skipped the lab, run `python -m pip install -r tools/requirements.txt` in the repository root. The host build below uses Python 3.10+, CMake 3.20+, Ninja, a C99 compiler and a C++11 compiler.

```sh
cmake -S . -B build/readme-host -G Ninja -DCMAKE_BUILD_TYPE=Release -DDPC_DEFCONFIG=host_all_defconfig
cmake --build build/readme-host --parallel 4
ctest --test-dir build/readme-host --output-on-failure --no-tests=error
python tools/ci/numerics_report.py --summary build/readme-host
cmake --install build/readme-host --prefix build/dpck-install
```

<details>
<summary>Run the standalone Buck example</summary>

The example consumes the installed package through `find_package(dpck CONFIG REQUIRED)` and links `dpck::dpck`.

```sh
cmake -S examples/host_buck_sim -B build/readme-buck_sim -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$PWD/build/dpck-install"
cmake --build build/readme-buck_sim
./build/readme-buck_sim/dpck_host_buck_sim build/readme-buck_sim
```

Expect `final Vout = 12.0000 V` and a 32-point sweep. This example uses a dual loop with current feedback. The [compensator experiment above](docs/verification/design_and_bindings.md#buck-lab) studies a voltage loop.

</details>

<details>
<summary>Simulate a PMSM drive and plot its startup</summary>

After installing the library, set `PYTHONPATH` as in [Quick start](#quick-start). The dual-loop field-oriented control example changes the speed reference from 60 to 100 rad/s at 150 ms.

```sh
cmake -S examples/host_foc_dual_loop -B build/readme-foc -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$PWD/build/dpck-install"
cmake --build build/readme-foc
./build/readme-foc/dpck_host_foc_dual_loop build/readme-foc
python -m dpck_tools.debug scope build/readme-foc/foc_scope.dpck --ch-names "Speed_rad_s,Iq_A,Id_A" --out-html build/readme-foc/foc_scope.html
```

Open `build/readme-foc/foc_scope.html` offline. The 256-point capture shows startup speed and d- and q-axis currents. The terminal prints the final speed at 300 ms, after the command change.

</details>

<details>
<summary>Cross-compile for STM32, Zynq-7000 or TI F28377S</summary>

Run the commands for your target from the repository root. Install the [Arm Cortex-M](docs/porting/cortex_m.md) or [Zynq](docs/porting/zynq7000.md) toolchain first. For [TI C2000](docs/porting/f2837xs.md) replace the example paths with your local installation directories.

```sh
cmake -S . -B build/stm32g4 -G Ninja -DCMAKE_BUILD_TYPE=Release -DDPC_DEFCONFIG=cortex_m4f_all_defconfig -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/arm-cortex-m4f-none-eabi.cmake
cmake --build build/stm32g4

cmake -S . -B build/stm32h7 -G Ninja -DCMAKE_BUILD_TYPE=Release -DDPC_DEFCONFIG=cortex_m7f_all_defconfig -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/arm-cortex-m7f-none-eabi.cmake
cmake --build build/stm32h7

cmake -S . -B build/zynq-cpu0 -G Ninja -DCMAKE_BUILD_TYPE=Release -DDPC_DEFCONFIG=zynq7000_cpu0_all_defconfig -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/arm-cortex-a9-none-eabi.cmake
cmake --build build/zynq-cpu0
ctest --test-dir build/zynq-cpu0 -V --no-tests=error

cmake -S . -B build/f2837xs -DDPC_DEFCONFIG=f2837xs_all_defconfig -DTI_CGT_ROOT="C:/ti/ti-cgt-c2000" -DC2000WARE_ROOT="C:/ti/c2000ware"
cmake --build build/f2837xs
```

</details>

### 3. Minimal C99 Example & Offline Design

Enable `MOD_PI` and link `dpck::dpck`. The first call prints `0.260`. In firmware, initialize once, update the error every 100 µs and keep printing outside the interrupt.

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

To generate a Type II compensator as a C99 configuration, run the offline design tool in the same terminal.

```sh
python -m dpck_tools.design --kind 2p2z --fs 100000 --fc 2000 --boost 45 --gain-db -20
```

---

## Documentation

- **Online Documentation Site** · [https://mcoder-lab.github.io/DPCK/](https://mcoder-lab.github.io/DPCK/) · [Local Index](docs/index.md)
- **User Manual** · [Architecture](docs/manual/01_architecture.md) · [Module Catalog](docs/manual/02_modules_catalog.md) · [Configuration & Integration](docs/manual/03_configuration_and_integration.md) · [C Examples](docs/manual/04_usage_examples.md) · [IDE Examples & Debug Tools](docs/manual/05_examples_and_debug_tools.md) · [L1/L2 Reference](docs/manual/06_l1_l2_algorithm_reference.md) · [L3 Applications](docs/manual/07_l3_application_reference.md) · [Benchmarks](docs/manual/08_performance_benchmarks.md)
- **Porting & Verification** · [ARM Cortex-M (STM32) Porting](docs/porting/cortex_m.md) · [Zynq-7000 Porting](docs/porting/zynq7000.md) · [TI F28377S Porting](docs/porting/f2837xs.md) · [Zynq-7020 Board Report](docs/verification/zynq7020_ps_board.md) · [Offline Design & Python Bindings](docs/verification/design_and_bindings.md) · [MISRA Deviations](docs/verification/misra_deviations.md)
- **Engineering Specs & Policy** · [Engineering Decisions](docs/spec/DPCK_Decisions.md) · [Coding Standard](docs/spec/DPCK_Coding_Standard.md) · [Kconfig Design](docs/spec/DPCK_Kconfig.md) · [Security Policy](SECURITY.md) · [Changelog](CHANGELOG.md)
- **Lab and numerical verification** · [Virtual power lab](docs/verification/power_lab.md) · [Precision and tolerances](docs/verification/numerics.md) · [Buck step response](docs/assets/studio-buck-lab.png) · [Combined disturbance](docs/assets/studio-buck-stress.png)

---

## Contributing, Contact & License

[@mcoder-lab](https://github.com/mcoder-lab) maintains DPCK and reports use at multiple companies. If you can share your experience, [describe your integration](https://github.com/mcoder-lab/DPCK/issues/new?template=integration.yml) with the target, modules and validation stage. Company names are optional.

[Contributing](CONTRIBUTING.md) · [Report a bug](https://github.com/mcoder-lab/DPCK/issues) · [Security policy](SECURITY.md) · [MISRA C deviations](docs/verification/misra_deviations.md) · [Changelog](CHANGELOG.md) · [Apache 2.0](LICENSE) · [NOTICE](NOTICE)
