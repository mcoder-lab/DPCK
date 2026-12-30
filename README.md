# DPCK · Digital Power Conversion Kit

[![CI on main](https://github.com/mcoder-lab/DPCK/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/mcoder-lab/DPCK/actions/workflows/ci.yml?query=branch%3Amain)
[![Docs](https://img.shields.io/badge/docs-Power%20Lab-007d79)](https://mcoder-lab.github.io/DPCK/verification/power_lab/)
[![Release](https://img.shields.io/github/v/release/mcoder-lab/DPCK?label=release)](https://github.com/mcoder-lab/DPCK/releases)
[![License](https://img.shields.io/badge/license-Apache--2.0-345070)](LICENSE)

**English** · [简体中文](README.zh-CN.md)

**Test digital power and motor control loops on a PC, then run the same C99 code on TI C2000, STM32 or Zynq-7000.** Start with one PI controller or simulate a complete power converter or motor drive. Your firmware controls sampling and scheduling. The library stores state in caller-provided structures and needs no heap allocation.

[Run a simulation](#quick-start) · [Use the C library](#c-library) · [121 modules](docs/manual/02_modules_catalog.md) · [42 examples](#examples) · [Studio and targets](#configuration-and-porting) · [Numerical results](#numerical-results) · [Documentation](https://mcoder-lab.github.io/DPCK/)

## What happens when the input drops and the load rises?

Simulate a 48 V to 12 V buck converter sampled at 100 kHz. At 10 ms the input drops to 43.2 V and the load resistance falls from 2 Ω to 1.6 Ω. Both recover at 20 ms. Only the coefficients change between runs. The **C implementation of the 2P2Z controller**, plant model and ADC noise sequence stay the same.

[![Simulated Buck output at both edges. The 1 kHz design reaches 10.42 and 13.77 V. The 2.5 kHz design reaches 10.90 and 13.18 V.](docs/assets/buck-comparison.svg)](docs/assets/buck-comparison.svg)

Increasing the weight on peak deviation selects a higher crossover frequency. The largest voltage excursion falls from **14.72% to 9.79%**, at the cost of phase margin and more overshoot on a reference step.

| Tuning objective | Peak deviation | Min. phase margin | +0.1 V step overshoot |
|---|---:|---:|---:|
| Equal weights · 1 kHz | 14.72% | 67.57° | 15.86 mV |
| Peak deviation weight ×8 · 2.5 kHz | 9.79% | 31.85° | 27.78 mV |

Both designs target 80° nominal phase margin. Time zero marks each event. Both plots use the same worst case for voltage deviation (56.4 µH, 80 µF, 1.5 cycles of PWM delay). The table gives the worst value of each metric across all cases. [Model, limits and scoring](docs/verification/power_lab.md) · [Bode plots](docs/assets/studio-bode.png)

## Quick start

For build and install instructions, jump to the [C library](#c-library).

To reproduce these results with DPCK and Studio **2.0.0**, extract [`dpck-v2.0.0-src.zip`](https://github.com/mcoder-lab/DPCK/releases/tag/v2.0.0) or use the checkout below. The four platform ZIPs contain firmware sources. Upgrading from 1.x? [Review the preset, Hall mapping and fault changes](CHANGELOG.md) and rebuild from scratch.

You need Python 3.10+, CMake 3.20+ and a native C compiler. With MSVC use Developer PowerShell. Run from the source directory. Skip the first two commands if you extracted the ZIP or already have a checkout.

```sh
git clone --branch v2.0.0 https://github.com/mcoder-lab/DPCK.git
cd DPCK
python -m pip install -r tools/requirements-lab.txt
```

Set `PYTHONPATH` once in the same terminal. Use `export PYTHONPATH=tools` in Bash or `$env:PYTHONPATH = "tools"` in PowerShell. Run the first command for a design, then the second to reproduce the comparison. Each output directory must be new.

```sh
python -m dpck_tools.lab --robust --out build/readme-buck
python -m dpck_tools.lab --robust --peak-weight 8 --out build/readme-peak
```

Of 96 candidate designs, nine pass the step tests. Each faces 85 transient cases and a stability analysis. Four meet all constraints. Compare them in `tradeoffs.csv`, inspect the waveform in `stress-combined.csv` and find the limiting case in `margins.csv`. Only an accepted design produces `buck_lab.h`. Its output is a duty **increment** to add to `buck_duty_bias`.

<details>
<summary>Run the other three labs or regenerate the plot</summary>

```sh
python -m dpck_tools.lab.power boost --out build/readme-boost
python -m dpck_tools.lab.power bidir --out build/readme-bidir
python -m dpck_tools.lab.power llc --out build/readme-llc
python tools/docs/plot_buck_readme.py build/readme-buck build/readme-peak --out build/buck-comparison.svg
```

Each additional lab tests nine PI gain pairs across nine component combinations by default. A successful run exports `power_pi.h` and the nominal and worst-case traces. Add `--check` to test just your gains. The [half-bridge LLC lab](docs/assets/studio-llc.png) uses a fundamental harmonic approximation and an output envelope. It cannot verify soft switching.

</details>

## C library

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
<summary>Integrate a PI controller in C</summary>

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

</details>

## Examples

| Application | Run on a PC | What to inspect |
|---|---|---|
| Motor drives | [PMSM dual-loop FOC](examples/host_foc_dual_loop/) · [Motor suite](examples/host_motor_suite/) | Speed and current traces, sensorless startup, field weakening and parameter identification |
| DC–DC converters | [Buck and FRA](examples/host_buck_sim/) · [Converter suite](examples/host_dcdc_suite/) | Prebiased startup, current sharing and phase shedding |
| Storage and solar | [Energy suite](examples/host_energy_suite/) | Charge sequencing, current reversal and MPPT |
| Grid converters | [PFC and inverters](examples/host_pfc_dcac_suite/) | Grid synchronization, low-voltage ride-through and grid-forming control |
| Real-time scheduling | [Common framework](examples/host_common_framework/) | State transitions, multi-rate control, parameter updates and triggered capture |

## Configuration and porting

With Tk installed and `PYTHONPATH` set as in [Quick start](#quick-start), run `python -m dpck_tools.studio`, or open `DPCK_Studio.bat` on Windows. The UI is in Chinese. Under **Buck 实验室 → 多目标整定**, run once with default weights, then set **扰动偏差权重** (peak deviation weight) to 8 and rerun. **多拓扑实验室** opens Boost, bidirectional Buck/Boost and half-bridge LLC.

To build firmware, open **工程示例**, choose a target and inspect the dependency tree. Studio filters the [example catalog](examples/catalog.json) by platform. The F28377S view shows 34 entries. Studio can export a new project or update the library and build manifests while preserving application code in `src/`.

[![Studio selecting the F28377S full-bridge LLC project and its 14 dependencies](docs/assets/studio-main.png)](docs/assets/studio-main.png)

Use [Kconfig](docs/manual/03_configuration_and_integration.md) to select just the code you need. The library includes 78 modules with double-precision variants and two CLA1 kernels. [Architecture](docs/assets/architecture-light.svg) · [C API examples](docs/manual/04_usage_examples.md) · [Debug tools](docs/manual/05_examples_and_debug_tools.md)

| Target | What [CI](.github/workflows/ci.yml) checks |
|---|---|
| [TI F28377S](docs/porting/f2837xs.md) | C28x CPU and CLA1 archives, CCS project and RAM test image |
| [STM32G4/F4/H7](docs/porting/cortex_m.md) | Cortex-M4F/M7F cross-builds and compilation of Studio exports |
| [Zynq-7000](docs/porting/zynq7000.md) | CPU0 and CPU1 builds, Cortex-A9 tests under QEMU |
| Windows and Linux | MSVC, GCC and Clang host tests, controller and plant checks, Studio rendering on Windows |

On the **v1.0.0** baseline, the [Zynq-7020 processor](docs/verification/zynq7020_ps_board.md) passed 168 software tests with synthetic ADC and PWM signals. In a separate 20 kHz run it handled all 1,000,000 timer interrupts without backlog.

The virtual lab and cross-builds do not validate a physical power stage, motor, switching losses or worst-case interrupt time. Verify timing, sensing and independent hardware protection on your target.

## Numerical results

The full host configuration runs **17,059,210 checks per precision** in `f32` and `f64`. The tests above write `numerics-f32.json` and `numerics-f64.json`. [Test cases and tolerances](docs/verification/numerics.md) · [Performance methodology](docs/manual/08_performance_benchmarks.md)

| Single-precision workload | Recorded result | Engineering cost |
|---|---|---|
| [Bidirectional metering](docs/verification/numerics.md#energy-error-budget), one million pairs of +1000 W / −999 W at 1 ms | Product compensation reduced absolute net error from 0.07251 J to 0.000366 J | Extra arithmetic, same storage |
| [Irregular LUT](docs/verification/numerics.md#相邻区间查询), adjacent intervals in both directions | Median cached lookup fell from 19.4 ns to 4.8 ns on Windows x86-64, GCC 8.1 | One index per stream. The uncached API can win on large jumps |
| [Sliding RMS](docs/verification/numerics.md#强脉冲后的滑窗-rms), small signal after a large pulse | Out-of-tolerance readings fell from 129,024 to 0 in 131,072 checks | Constant-time updates, up to 64 squares summed per read |

## Maintenance and adoption

[@mcoder-lab](https://github.com/mcoder-lab) maintains DPCK and reports use at multiple companies. If you can share your experience, [describe your integration](https://github.com/mcoder-lab/DPCK/issues/new?template=integration.yml) with the target, modules and validation stage. Company names are optional.

[Contributing](CONTRIBUTING.md) · [Report a bug](https://github.com/mcoder-lab/DPCK/issues) · [Security policy](SECURITY.md) · [MISRA C deviations](docs/verification/misra_deviations.md) · [Changelog](CHANGELOG.md) · [Apache 2.0](LICENSE) · [NOTICE](NOTICE)
