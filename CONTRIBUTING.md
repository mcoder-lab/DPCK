# Contributing to DPCK

Thank you for your interest in contributing to **DPCK (Digital Power Conversion Kit)**!

## Engineering Principles

Every contribution to the C99 runtime (`include/`, `src/`, `port/`) must preserve DPCK's core invariants:

1. **Zero dynamic memory allocation** — No `malloc`, `calloc`, `realloc`, or `free`. All algorithm instances are fixed-size structs owned by the caller.
2. **Strict unidirectional layering (`L0 -> L1 -> L2 -> L3`)** — Lower layers must never include headers from upper layers. Compiler and platform `#ifdef` guards belong exclusively in `L0` and `port/`.
3. **Hard real-time determinism** — Fast-loop entry points (`*_run_*`, `*_fast_step_*`) must have bounded execution time, no recursion, and no dynamic dispatch. Put parameter validation in `*_init_*` and `*_update_cfg_*`.
4. **Hardware-agnostic algorithms** — Never access chip peripheral registers inside `src/`. Keep hardware drivers in your BSP or `examples/`.
5. **Single source of truth** — Register new modules in Kconfig and regenerate `modules.json` / `include/dpck.h` via `tools/meta/sync_modules.py`. Keep `f32 -> f64` mirrors synchronized via `tools/codegen/gen_precision.py`.
6. **C99 & MISRA C:2012 alignment** — UTF-8 without BOM, LF line endings, 120-column line width, aligned struct `/**<` member comments. See [docs/spec/DPCK_Coding_Standard.md](docs/spec/DPCK_Coding_Standard.md) and [docs/verification/misra_deviations.md](docs/verification/misra_deviations.md).

## Development Workflow

1. Fork the repository and create your feature branch from `develop`:
   ```sh
   git checkout -b feat/my-feature develop
   ```
2. Install Python tooling dependencies:
   ```sh
   python -m pip install -r tools/requirements.txt
   ```
3. Run the local quality gates before opening a pull request:
   ```sh
   python -B tools/ci/check_tree.py
   python -B tools/ci/check_code_style.py --check
   python -B tools/codegen/gen_precision.py --check
   python -B tools/meta/sync_modules.py --check
   python -B tools/ci/check_configs.py
   python -B tools/ci/check_development_plan.py
   python -B -m unittest discover -s tools/ci -p "test_*.py"
   ```
4. Build and run the host CTest suite:
   ```sh
   cmake -S . -B build/host -DCMAKE_BUILD_TYPE=Release -DDPC_DEFCONFIG=host_m3_defconfig
   cmake --build build/host --config Release
   ctest --test-dir build/host -C Release --output-on-failure --no-tests=error
   ```
5. Open a Pull Request targeting `develop` with a clear description of the change, mathematical basis (for new algorithms), and test evidence.

## Safety Notice

DPCK provides control algorithms and software-level protection logic only. Pull requests must not claim hardware electrical safety certification based solely on software, SIL, or PS-only verification.

## License

By contributing, you agree that your contributions will be licensed under the [Apache License 2.0](LICENSE).
