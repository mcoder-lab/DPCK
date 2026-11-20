# SPDX-License-Identifier: Apache-2.0
"""Guard the persistent B0-B8 plan and its L0/L1/L2 module inventory."""

import importlib.util
from pathlib import Path
import re
from collections import Counter

ROOT = Path(__file__).resolve().parents[2]
DOCS = ROOT / "docs/development"


def load_config_module():
    source = ROOT / "tools/kconfig/dpc_kconfig.py"
    spec = importlib.util.spec_from_file_location("dpc_kconfig_plan", source)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def verify():
    modules = load_config_module()
    names = modules.l0_l2_modules(modules.new_config())
    inventory = (DOCS / "l0_l2_module_inventory.md").read_text(encoding="utf-8")
    found = re.findall(r"^\|\s*`(MOD_[A-Z0-9_]+)`\s*\|", inventory, flags=re.MULTILINE)
    counts = Counter(found)
    repeats = sorted(name for name, count in counts.items() if count != 1)
    if repeats or set(found) != set(names):
        raise ValueError(f"inventory mismatch: missing={sorted(set(names) - set(found))}; "
                         f"extra={sorted(set(found) - set(names))}; duplicates={repeats}")
    roadmap = (DOCS / "l0_l2_roadmap.md").read_text(encoding="utf-8")
    acceptance = (DOCS / "b0_acceptance.md").read_text(encoding="utf-8")
    b1 = (DOCS / "b1_acceptance.md").read_text(encoding="utf-8")
    b2 = (DOCS / "b2_acceptance.md").read_text(encoding="utf-8")
    b3 = (DOCS / "b3_acceptance.md").read_text(encoding="utf-8")
    b4_file = DOCS / "b4_acceptance.md"
    b4_design = ROOT / "docs/algorithms/L2/ctrl/b4.md"
    if (not b4_file.is_file() or not b4_design.is_file() or
            "B4" not in b4_file.read_text(encoding="utf-8") or
            "2DOF" not in b4_design.read_text(encoding="utf-8")):
        raise ValueError("B4 controller/reference design or acceptance record is missing")
    b5_file = DOCS / "b5_acceptance.md"
    b5_design = ROOT / "docs/algorithms/L2/pe/b5.md"
    if (not b5_file.is_file() or not b5_design.is_file() or
            "B5" not in b5_file.read_text(encoding="utf-8") or
            "THD" not in b5_design.read_text(encoding="utf-8")):
        raise ValueError("B5 measurement/protection design or acceptance record is missing")
    b6_file = DOCS / "b6_acceptance.md"
    b6_design = ROOT / "docs/algorithms/L2/ctrl/observer/b6.md"
    if (not b6_file.is_file() or not b6_design.is_file() or
            "B6" not in b6_file.read_text(encoding="utf-8") or
            "DDSRF" not in b6_design.read_text(encoding="utf-8")):
        raise ValueError("B6 synchronization/observer design or acceptance record is missing")
    b7_file = DOCS / "b7_acceptance.md"
    b7_design = ROOT / "docs/algorithms/L2/pe/b7.md"
    if (not b7_file.is_file() or not b7_design.is_file() or
            "B7" not in b7_file.read_text(encoding="utf-8") or
            "Holtz" not in b7_design.read_text(encoding="utf-8")):
        raise ValueError("B7 modulation design or acceptance record is missing")
    b8_file = DOCS / "b8_acceptance.md"
    misra_file = ROOT / "docs/verification/misra_deviations.md"
    if (not b8_file.is_file() or not misra_file.is_file() or
            "B8" not in b8_file.read_text(encoding="utf-8") or
            "DEV-01" not in misra_file.read_text(encoding="utf-8")):
        raise ValueError("B8 acceptance record or MISRA deviation register is missing")
    dsp_design = ROOT / "docs/algorithms/L1/dsp/b3.md"
    if (not dsp_design.is_file() or "B3" not in b3 or
            "SDFT" not in dsp_design.read_text(encoding="utf-8")):
        raise ValueError("B3 DSP design or acceptance record is missing")
    math_design = ROOT / "docs/algorithms/L1/math/b2.md"
    if not math_design.is_file() or "B2" not in b2 or "Welford" not in math_design.read_text(encoding="utf-8"):
        raise ValueError("B2 math design or acceptance record is missing")
    foundation = ROOT / "docs/algorithms/L0/core/foundations.md"
    if not foundation.is_file() or "B1" not in b1 or "dpc_flush_tiny_f32" not in foundation.read_text(encoding="utf-8"):
        raise ValueError("B1 L0 algorithm contract or acceptance record is missing")
    for index in range(9):
        if f"### B{index} " not in roadmap:
            raise ValueError(f"B{index} roadmap section absent")
    for index in range(1, 7):
        label = f"B0-{index:02d}"
        if label not in roadmap or label not in acceptance:
            raise ValueError(f"{label} missing from plan or acceptance")
    for file in ("development_checklist.md", "module_delivery_template.md"):
        if not (DOCS / file).is_file():
            raise ValueError(f"missing reusable plan file: {file}")
    readme = (ROOT / "README.md").read_text(encoding="utf-8")
    if "docs/development/l0_l2_roadmap.md" not in readme:
        raise ValueError("README missing developer planning entry")
    print(f"DPCK development plan consistent: {len(names)} L1/L2 modules, B0-B8")


if __name__ == "__main__":
    verify()
