# SPDX-License-Identifier: Apache-2.0
"""Verify end-to-end examples: Host Buck + FOC via find_package, debug tools, CCS F28377S, optional Vitis."""

import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[2]


def run(cmd, cwd=ROOT, env=None):
    merged_env = os.environ.copy()
    if env:
        merged_env.update(env)
    proc = subprocess.run([str(c) for c in cmd], cwd=cwd, env=merged_env, capture_output=True, text=True)
    if proc.returncode != 0:
        sys.exit(
            "FAILED: " + " ".join(str(c) for c in cmd)
            + "\n--- STDOUT ---\n" + proc.stdout[-4000:]
            + "\n--- STDERR ---\n" + proc.stderr[-4000:]
        )
    return proc.stdout


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--generator", default="MinGW Makefiles", help="CMake generator for host examples")
    parser.add_argument("--cgt", type=Path, help="Optional TI C2000 CGT root to build examples/ccs_f28377s")
    parser.add_argument("--xsct", type=Path, help="Optional Vitis xsct to build examples/vitis_zynq7020")
    parser.add_argument("--xsa", type=Path, help="Optional Zynq-7000 .xsa hardware file (required with --xsct)")
    args = parser.parse_args()

    # 1. Host install + build/run host_buck_sim & host_foc_dual_loop + dpck_tools.debug end-to-end
    with tempfile.TemporaryDirectory(prefix="dpck-ex-ci-") as tmp:
        base = Path(tmp)
        build_dpck = base / "dpck_build"
        prefix = base / "install"
        cfg_file = base / "host_examples.config"
        # Enable full library + L3 common modules for examples
        run([
            sys.executable, "-B", ROOT / "tools/kconfig/dpc_kconfig.py",
            "defconfig", ROOT / "configs/host_all_defconfig", "-o", build_dpck,
        ])
        cfg_text = (build_dpck / ".config").read_text(encoding="utf-8")
        for sym in ("MOD_FSM", "MOD_RATEDIV", "MOD_PARAM_SHADOW", "MOD_SEQ", "MOD_SCOPE"):
            cfg_text = cfg_text.replace(f"# DPC_CFG_{sym} is not set", f"DPC_CFG_{sym}=y")
            if f"DPC_CFG_{sym}=y" not in cfg_text:
                cfg_text += f"\nDPC_CFG_{sym}=y\n"
        cfg_file.write_text(cfg_text, encoding="utf-8")

        run([
            "cmake", "-S", ROOT, "-B", build_dpck, "-G", args.generator,
            "-DCMAKE_BUILD_TYPE=Release", f"-DDPC_CONFIG_FILE={cfg_file}",
        ])
        run(["cmake", "--build", build_dpck, "--target", "dpck", "--parallel", "4"])
        run(["cmake", "--install", build_dpck, "--prefix", prefix])

        env_py = {"PYTHONPATH": str(ROOT / "tools")}
        for ex_name, exe_name, needs_dir in (
            ("host_buck_sim", "dpck_host_buck_sim", True),
            ("host_foc_dual_loop", "dpck_host_foc_dual_loop", True),
            ("host_common_framework", "dpck_host_common_framework", True),
            ("host_dcdc_suite", "dpck_host_dcdc_suite", False),
            ("host_pfc_dcac_suite", "dpck_host_pfc_dcac_suite", False),
            ("host_energy_suite", "dpck_host_energy_suite", False),
            ("host_motor_suite", "dpck_host_motor_suite", False),
        ):
            ex_build = base / ex_name
            run([
                "cmake", "-S", ROOT / "examples" / ex_name, "-B", ex_build,
                "-G", args.generator, "-DCMAKE_BUILD_TYPE=Release",
                f"-DCMAKE_PREFIX_PATH={prefix}",
            ])
            run(["cmake", "--build", ex_build, "--parallel", "4"])
            exe = ex_build / (exe_name + (".exe" if os.name == "nt" else ""))
            out = run([exe, ex_build] if needs_dir else [exe])
            print(out.strip(), flush=True)

        # Verify dpck_tools.debug decodes real C-produced frames and renders HTML
        buck_dir = base / "host_buck_sim"
        foc_dir = base / "host_foc_dual_loop"
        common_dir = base / "host_common_framework"
        out_s1 = run([
            sys.executable, "-B", "-m", "dpck_tools.debug", "scope", buck_dir / "buck_scope.dpck",
            "--ch-names", "Vout,IL,Duty", "--out-html", buck_dir / "buck.html", "--out-csv", buck_dir / "buck.csv",
        ], env=env_py)
        out_f1 = run([
            sys.executable, "-B", "-m", "dpck_tools.debug", "fra", buck_dir / "buck_fra.dpck",
            "--out-html", buck_dir / "bode.html", "--out-json", buck_dir / "loop.json", "--design-type", "type2",
            "--fs", "100000", "--fc", "2000", "--pm", "55",
        ], env=env_py)
        report = json.loads((buck_dir / "loop.json").read_text(encoding="utf-8"))
        if (len(report["crossings"]) != 3 or not report["warnings"]
                or abs(report["target"]["loop_db"]) > 0.01
                or abs(report["target"]["phase_reserve_deg"] - 55) > 0.1):
            raise AssertionError("Buck Type II design must hit its local target and flag all three crossings")
        print(run([sys.executable, "-B", ROOT / "tools/ci/check_buck_fra.py",
                   buck_dir / "buck_fra.dpck", buck_dir / "loop.json"]).strip(), flush=True)
        out_s2 = run([
            sys.executable, "-B", "-m", "dpck_tools.debug", "scope", foc_dir / "foc_scope.dpck",
            "--ch-names", "Speed,Iq,Id", "--out-html", foc_dir / "foc.html",
        ], env=env_py)
        out_s3 = run([
            sys.executable, "-B", "-m", "dpck_tools.debug", "scope", common_dir / "common_scope.dpck",
            "--ch-names", "Vout,Vref,IL", "--out-html", common_dir / "common.html",
        ], env=env_py)
        for p in (buck_dir / "buck.html", buck_dir / "buck.csv", buck_dir / "bode.html",
                  foc_dir / "foc.html", common_dir / "common.html"):
            if not p.is_file() or p.stat().st_size < 200:
                raise AssertionError(f"missing or empty generated debug artifact: {p}")
        print(out_s1.strip(), flush=True)
        print(out_f1.splitlines()[0], flush=True)
        print(out_s2.strip(), flush=True)
        print(out_s3.strip(), flush=True)

    # 2. Validate CCS 12.8.0 projectspec XML and optionally compile with cl2000
    spec_path = ROOT / "examples/ccs_f28377s/dpck_f28377s_demo.projectspec"
    ET.parse(spec_path)
    if args.cgt:
        with tempfile.TemporaryDirectory(prefix="dpck-ccs-ci-") as tmp_ccs:
            out_ccs = run([
                sys.executable, "-B", ROOT / "examples/ccs_f28377s/sync_ccs_project.py",
                "--build", "--cgt", args.cgt, "--build-dir", tmp_ccs,
            ])
            print(out_ccs.strip(), flush=True)
    else:
        print("PASS CCS 12.8.0 projectspec XML valid (pass --cgt to also compile .out)", flush=True)

    # 3. Optionally build Vitis workspace against a user-supplied Zynq-7000 .xsa
    if args.xsct and args.xsa:
        with tempfile.TemporaryDirectory(prefix="dpck-vitis-ci-", ignore_cleanup_errors=True) as tmp_v:
            out_v = run([
                sys.executable, "-B", ROOT / "examples/vitis_zynq7020/build_vitis_project.py",
                "--ws", Path(tmp_v) / "ws", "--xsa", args.xsa, "--xsct", args.xsct,
            ])
            print(out_v.splitlines()[-3:], flush=True)

    print("PASS: All DPCK examples and debug tools verified.")


if __name__ == "__main__":
    main()
