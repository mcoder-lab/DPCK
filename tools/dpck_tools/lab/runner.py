# SPDX-License-Identifier: Apache-2.0
"""Build a private host probe and batch the C measurements by design."""

import math
import os
from pathlib import Path
import shutil
import subprocess
import sys

from ..studio.session import kconfig_command, resolve_repo_root

ROOT = resolve_repo_root()
NATIVE_DIR = ROOT / "tools" / "dpck_tools" / "lab" / "native"


def _run(cmd, data=None):
    proc = subprocess.run(cmd, input=data, capture_output=True, text=True, timeout=120,
                          encoding="utf-8", errors="replace", cwd=ROOT,
                          creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    if proc.returncode:
        raise RuntimeError(f"{cmd[0]} failed ({proc.returncode})\n{proc.stdout[-600:]}\n{proc.stderr[-1200:]}")
    return proc.stdout


def build_probe(work, generator=None, *, power=False):
    """Use a fresh host-only configuration. Never read or change the Studio project."""
    work = Path(work).resolve()
    _run(kconfig_command("defconfig", ROOT / "configs/host_all_defconfig", "-o", work))
    if generator is None and not os.getenv("CMAKE_GENERATOR") and shutil.which("ninja"):
        if os.name != "nt" or shutil.which("gcc") or shutil.which("cl"):
            generator = "Ninja"
    flags = ["-G", generator] if generator else []
    _run(["cmake", "-S", NATIVE_DIR, "-B", work, *flags, "-DCMAKE_BUILD_TYPE=Release",
          f"-DDPCK_LAB_POWER={'ON' if power else 'OFF'}"])
    _run(["cmake", "--build", work, "--config", "Release"])
    name = "power_step" if power else "buck_step"
    return work / (name + (".exe" if os.name == "nt" else ""))


def steps(exe, p, cfg, cases, trace=None):
    ticks = round(p.fs * .1)
    lines = [f"{len(cfg['a'])} {ticks} {round(p.fs * .01)} {len(cases)} {p.step} {1000.0 / p.fs}",
             " ".join(map(str, [*cfg["b"], *cfg["a"]]))]
    for plant, delay in cases:
        bias = p.vout * (1.0 + p.dcr / plant.load) / plant.vin
        lines.append(" ".join(map(str, [delay, bias, *plant.f.flat, *plant.g])))
    output = _run([exe], "\n".join(lines) + "\n").splitlines()
    if len(cases) == 1:
        if trace is not None:
            for row in output[:-1]:
                t, dv, di, duty = map(float, row[1:].split(","))
                trace.append(dict(time_ms=t, vout_v=p.vout+dv, delta_a=di, duty=duty))
        output = output[-1:]
    if len(output) != len(cases):
        raise ValueError("Incomplete Buck C step results")
    result = []
    for index, row in enumerate(output):
        key, cutoff, clips, peak, settle, tail, current = row.split(",")
        peak, settle, tail, current = map(float, (peak, settle, tail, current))
        cutoff, clips = int(cutoff), int(clips)
        if (int(key) != index or not all(map(math.isfinite, (peak, settle, tail, current)))
                or not 0 <= cutoff <= ticks or not 0 <= clips <= ticks or current < 0
                or (cutoff and (peak, settle, tail) != (-1., -1., -1.))
                or (not cutoff and (peak < 0 or tail < 0 or not (settle == -1 or 0 < settle <= 101)))):
            raise ValueError("Invalid C step measurement")
        result.append(dict(stop_sample=cutoff, clipped_samples=clips, overshoot_pct=peak,
                           settle_2pct_ms=settle, tail_max_error_mv=tail, peak_delta_a=current))
    return result
