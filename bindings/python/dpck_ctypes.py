# SPDX-License-Identifier: Apache-2.0
"""Build and load a native DPCK shared library via ctypes for Python closed-loop simulation."""

import ctypes
import importlib.util
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
SHIM = ROOT / "bindings/python/dpc_py_shim.c"
SELECTED = (
    "PLATFORM_HOST",
    "APP_BUCK",
    "MOD_3P3Z",
    "MOD_SVPWM",
    "MOD_OVERMOD",
    "MOD_SCOPE",
)


def _load_kconfig():
    spec = importlib.util.spec_from_file_location("dpck_py_kconf", ROOT / "tools/kconfig/dpc_kconfig.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def build_shared_library(build_dir, compiler="gcc"):
    """Compile selected DPCK C sources and dpc_py_shim.c into a native shared library."""
    out_dir = Path(build_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    kmod = _load_kconfig()
    cfg = kmod.new_config()
    for sym in SELECTED:
        cfg.syms[sym].set_value("y")
    kmod.generate(cfg, out_dir)
    sources = (out_dir / "generated/dpc_sources.txt").read_text(encoding="utf-8").splitlines()
    lib_name = "dpck_bindings.dll" if sys.platform == "win32" else "libdpck_bindings.so"
    lib_path = out_dir / lib_name
    cmd = [
        compiler, "-std=c99", "-O2", "-shared",
        "-Wall", "-Wextra", "-Werror",
        "-I", str(ROOT / "include"),
        "-I", str(out_dir / "generated"),
    ]
    if sys.platform != "win32":
        cmd.append("-fPIC")
    cmd.extend(str(ROOT / src) for src in sources)
    cmd.append(str(SHIM))
    cmd.extend(["-lm", "-o", str(lib_path)])
    proc = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True)
    if proc.returncode:
        raise RuntimeError(f"Failed to build DPCK ctypes library:\n{proc.stdout}\n{proc.stderr}")
    return lib_path


class DpckLibrary:
    """Thin ctypes facade over the live compiled DPCK C algorithms."""

    def __init__(self, lib_path):
        self._lib = ctypes.CDLL(str(lib_path))
        f32 = ctypes.c_float
        u16 = ctypes.c_uint16
        u32 = ctypes.c_uint32
        i16 = ctypes.c_int16
        vp = ctypes.c_void_p

        self._lib.dpc_py_version_get.restype = u32
        self._lib.dpc_py_sizeof_buck.restype = u32
        self._lib.dpc_py_sizeof_scope.restype = u32
        self._lib.dpc_py_sizeof_2p2z.restype = u32
        self._lib.dpc_py_sizeof_overmod.restype = u32

        self._lib.dpc_py_2p2z_init.argtypes = [vp, ctypes.POINTER(f32), ctypes.POINTER(f32), f32, f32]
        self._lib.dpc_py_2p2z_init.restype = i16
        self._lib.dpc_py_2p2z_run.argtypes = [vp, f32]
        self._lib.dpc_py_2p2z_run.restype = f32

        self._lib.dpc_py_buck_voltage_init.argtypes = [
            vp, f32, f32, f32, f32, f32, f32,
            ctypes.POINTER(f32), ctypes.POINTER(f32), f32, f32,
        ]
        self._lib.dpc_py_buck_voltage_init.restype = i16
        self._lib.dpc_py_buck_fast_step.argtypes = [
            vp, f32, f32, f32, f32, u32, u32,
            ctypes.POINTER(f32), ctypes.POINTER(u32),
        ]
        self._lib.dpc_py_buck_fast_step.restype = None

        self._lib.dpc_py_overmod_svpwm.argtypes = [
            vp, f32, u16, f32, f32, f32,
            ctypes.POINTER(f32), ctypes.POINTER(u16),
        ]
        self._lib.dpc_py_overmod_svpwm.restype = i16

        self._lib.dpc_py_scope_init_arm.argtypes = [vp, f32, u32, u32, u32, u16, u16, u16]
        self._lib.dpc_py_scope_init_arm.restype = i16
        self._lib.dpc_py_scope_push.argtypes = [vp, ctypes.POINTER(f32)]
        self._lib.dpc_py_scope_push.restype = i16
        self._lib.dpc_py_scope_state.argtypes = [vp]
        self._lib.dpc_py_scope_state.restype = u16
        self._lib.dpc_py_scope_read.argtypes = [vp, u32, u16, ctypes.POINTER(f32)]
        self._lib.dpc_py_scope_read.restype = i16

    def close(self):
        if self._lib is not None:
            handle = self._lib._handle
            self._lib = None
            if sys.platform == "win32":
                kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
                kernel32.FreeLibrary.argtypes = [ctypes.c_void_p]
                kernel32.FreeLibrary(handle)

    def __enter__(self):
        return self

    def __exit__(self, exc_type, exc, tb):
        self.close()
        return False

    def version(self):
        return int(self._lib.dpc_py_version_get())

    def overmod_svpwm(self, alpha, beta, max_mi=1.0, enable_mode2=1, guard=0.02):
        buf = ctypes.create_string_buffer(self._lib.dpc_py_sizeof_overmod())
        duty = (ctypes.c_float * 3)()
        region = ctypes.c_uint16(0)
        rc = self._lib.dpc_py_overmod_svpwm(
            buf, max_mi, enable_mode2, alpha, beta, guard, duty, ctypes.byref(region)
        )
        if rc != 0:
            raise ValueError(f"dpc_py_overmod_svpwm failed: {rc}")
        return (duty[0], duty[1], duty[2]), int(region.value)

    def simulate_buck_voltage_mode(
        self, comp_cfg, vin=48.0, vref=12.0, l_h=47e-6, c_f=100e-6, r_load=2.0,
        r_l=0.15, fs=100000.0, steps=6000, slew=3000.0,
    ):
        """Run averaged Buck LC plant closed-loop against real C dpc_buck & dpc_scope."""
        ts = 1.0 / fs
        buck = ctypes.create_string_buffer(self._lib.dpc_py_sizeof_buck())
        b_arr = (ctypes.c_float * 3)(*comp_cfg["b"])
        a_arr = (ctypes.c_float * 2)(*comp_cfg["a"])
        rc = self._lib.dpc_py_buck_voltage_init(
            buck, ts, slew, 20.0, 60.0, 20.0, 25.0, b_arr, a_arr,
            comp_cfg["out_min"], comp_cfg["out_max"],
        )
        if rc != 0:
            raise ValueError(f"dpc_buck_init failed: {rc}")

        scope = ctypes.create_string_buffer(self._lib.dpc_py_sizeof_scope())
        rc = self._lib.dpc_py_scope_init_arm(scope, 6.0, 64, 8, 4, 3, 0, 1)
        if rc != 0:
            raise ValueError(f"dpc_scope_init_arm failed: {rc}")

        vout = 0.0
        il = 0.0
        out_f = (ctypes.c_float * 3)()
        out_u = (ctypes.c_uint32 * 2)()
        sample = (ctypes.c_float * 3)()
        sub = 4
        dt = ts / sub

        for _ in range(steps):
            self._lib.dpc_py_buck_fast_step(
                buck, vin, vout, il, vref, 1, 1, out_f, out_u
            )
            duty = out_f[0] if out_u[0] else 0.0
            sample[0] = vout
            sample[1] = il
            sample[2] = duty
            self._lib.dpc_py_scope_push(scope, sample)
            for _ in range(sub):
                di = (duty * vin - vout - r_l * il) / l_h
                dv = (il - vout / r_load) / c_f
                il += di * dt
                vout += dv * dt

        captured = []
        if self._lib.dpc_py_scope_state(scope) == 3:
            val = ctypes.c_float(0.0)
            for idx in range(64):
                row = []
                for ch in range(3):
                    self._lib.dpc_py_scope_read(scope, idx, ch, ctypes.byref(val))
                    row.append(float(val.value))
                captured.append(tuple(row))
        return {
            "vout_final": vout,
            "il_final": il,
            "duty_final": float(out_f[0]),
            "faults": int(out_u[1]),
            "scope_state": int(self._lib.dpc_py_scope_state(scope)),
            "scope_trace": captured,
        }
