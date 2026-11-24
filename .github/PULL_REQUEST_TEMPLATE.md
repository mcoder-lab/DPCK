## Summary

<!-- Briefly explain what this PR changes and why. -->

## Type of Change

- [ ] Bug fix
- [ ] New algorithm / application module
- [ ] New silicon port / IDE exporter
- [ ] Documentation / CI / Tooling

## Verification Checklist

- [ ] `python -B tools/ci/check_tree.py` passes
- [ ] `python -B tools/ci/check_code_style.py --check` passes
- [ ] `python -B tools/meta/sync_modules.py --check` passes
- [ ] `python -B tools/codegen/gen_precision.py --check` passes
- [ ] `python -B tools/ci/check_configs.py` passes
- [ ] `python -B -m unittest discover -s tools/ci -p "test_*.py"` passes
- [ ] Host CTest / target build verified (attach summary below if applicable)

## Safety Boundary Note

<!-- Confirm that no unverified hardware electrical safety claims are introduced. -->
