# SPDX-License-Identifier: Apache-2.0
"""Independent B7 L2 modulation reference oracle and golden vector generator."""

import argparse
import math
from pathlib import Path
import struct
import sys

ROOT = Path(__file__).resolve().parents[5]
OUTPUT = ROOT / "test/golden/L2/pe/dpc_b7_vectors.h"

SQRT3 = math.sqrt(3.0)
INV_SQRT3 = 1.0 / SQRT3
HALF_SQRT3 = 0.5 * SQRT3
MI_LIN = math.pi / (2.0 * SQRT3)
MI_12 = 0.5 * SQRT3 * math.log(3.0)

UC_TABLE = (
    0.0, 0.0827070, 0.1200190, 0.1502047, 0.1769087, 0.2015676,
    0.2249483, 0.2475419, 0.2697126, 0.2917701, 0.3140180, 0.3367997,
    0.3605656, 0.3860050, 0.4143960, 0.4489655, 0.5235988,
)
AH_TABLE = (
    0.0, 0.0168539, 0.0342559, 0.0522669, 0.0709597, 0.0904228,
    0.1107653, 0.1321243, 0.1546765, 0.1786561, 0.2043848, 0.2323260,
    0.2631910, 0.2981780, 0.3396241, 0.3935659, 0.5235988,
)

ANGLES = tuple((2 * k + 1) * math.pi / 12.0 for k in range(12))
SPWM_1PH_MODS = (-1.2, -0.6, -0.02, 0.0, 0.5, 1.1)
MINPULSE_DUTIES = (0.0, 0.02, 0.04, 0.06, 0.5, 0.94, 0.96, 1.0)
OVERMOD_CASES = (
    (0.45, 0.35),
    (0.92 / (0.5 * math.pi), 0.20),
    (0.945 / (0.5 * math.pi), 0.52),
    (0.965 / (0.5 * math.pi), 0.05),
    (0.965 / (0.5 * math.pi), 0.50),
    (0.985 / (0.5 * math.pi), 0.98),
    (1.05 / (0.5 * math.pi), 0.25),
    (1.05 / (0.5 * math.pi), 3.90),
)


def f32(x):
    return struct.unpack("<f", struct.pack("<f", x))[0]


def clamp(v, lo, hi):
    return max(lo, min(hi, v))


def inv_clarke(alpha, beta):
    return (
        alpha,
        -0.5 * alpha + HALF_SQRT3 * beta,
        -0.5 * alpha - HALF_SQRT3 * beta,
    )


def lut16(table, norm):
    pos = clamp(norm, 0.0, 1.0) * 16.0
    idx = int(pos)
    if idx >= 16:
        return table[16]
    frac = pos - idx
    return table[idx] + frac * (table[idx + 1] - table[idx])


def ref_dpwm(alpha, beta, guard, mode):
    pa, pb, pc = inv_clarke(alpha, beta)
    vals = (pa, pb, pc)
    low = min(vals)
    high = max(vals)
    if mode == 0:
        clamp_high = 0
    elif mode == 1:
        clamp_high = 1
    elif mode == 2:
        ra = HALF_SQRT3 * alpha - 0.5 * beta
        rb = 0.5 * alpha + HALF_SQRT3 * beta
        w = inv_clarke(ra, rb)
        clamp_high = 1 if (max(w) + min(w)) >= 0.0 else 0
    elif mode == 3:
        clamp_high = 1 if (high + low) >= 0.0 else 0
    elif mode == 4:
        ra = HALF_SQRT3 * alpha + 0.5 * beta
        rb = -0.5 * alpha + HALF_SQRT3 * beta
        w = inv_clarke(ra, rb)
        clamp_high = 1 if (max(w) + min(w)) >= 0.0 else 0
    else:
        clamp_high = 1 if (high + low) < 0.0 else 0
    upper = 1.0 - guard
    offset = (upper - high) if clamp_high else (guard - low)
    return tuple(clamp(v + offset, guard, upper) for v in vals)


def ref_overmod(alpha, beta):
    mag = math.hypot(alpha, beta)
    mi_raw = mag * (0.5 * math.pi)
    if mi_raw <= MI_LIN:
        return alpha, beta, mi_raw, 0
    theta = math.atan2(beta, alpha)
    theta_pos = theta + math.tau if theta < 0.0 else theta
    sec = min(5, int(theta_pos * (3.0 / math.pi)))
    base = sec * (math.pi / 3.0)
    gamma = clamp(theta_pos - base, 0.0, math.pi / 3.0)
    mi_eff = min(mi_raw, 1.0)
    if mi_eff <= MI_12:
        norm = (mi_eff - MI_LIN) / (MI_12 - MI_LIN)
        uc = lut16(UC_TABLE, norm)
        r_c = INV_SQRT3 / math.cos(uc)
        r_hex = INV_SQRT3 / math.cos(gamma - math.pi / 6.0)
        r_out = min(r_c, r_hex)
        scale = r_out / mag
        return alpha * scale, beta * scale, mi_eff, 1
    if mi_eff >= 0.999999:
        g_out = 0.0 if gamma < (math.pi / 6.0) else (math.pi / 3.0)
        r_out = 2.0 / 3.0
        region = 3
    else:
        norm = (mi_eff - MI_12) / (1.0 - MI_12)
        ah = lut16(AH_TABLE, norm)
        if gamma <= ah:
            g_out = 0.0
            r_out = 2.0 / 3.0
        elif gamma >= (math.pi / 3.0 - ah):
            g_out = math.pi / 3.0
            r_out = 2.0 / 3.0
        else:
            g_out = (gamma - ah) * (math.pi / 3.0) / (math.pi / 3.0 - 2.0 * ah)
            r_out = INV_SQRT3 / math.cos(g_out - math.pi / 6.0)
        region = 2
    ang = base + g_out
    return r_out * math.cos(ang), r_out * math.sin(ang), mi_eff, region


def compute(precision):
    q = f32 if precision == "f32" else (lambda x: x)
    guard = 0.02
    radius = 0.50
    ab_in = []
    sv7, sv5_min, sv5_max, spwm3, thi_out = [], [], [], [], []
    dpwm1, dpwm0, dpwm2, dpwm3 = [], [], [], []
    for theta in ANGLES:
        a = radius * math.cos(theta)
        b = radius * math.sin(theta)
        ab_in.extend((a, b))
        pa, pb, pc = inv_clarke(a, b)
        lo, hi = min(pa, pb, pc), max(pa, pb, pc)
        off7 = 0.5 - 0.5 * (lo + hi)
        sv7.extend(clamp(v + off7, guard, 1.0 - guard) for v in (pa, pb, pc))
        sv5_min.extend(clamp(v + guard - lo, guard, 1.0 - guard) for v in (pa, pb, pc))
        sv5_max.extend(clamp(v + (1.0 - guard) - hi, guard, 1.0 - guard) for v in (pa, pb, pc))
        spwm3.extend(clamp(0.5 + v, guard, 1.0 - guard) for v in (pa, pb, pc))
        v3 = 4.0 * pa * pb * pc / (a * a + b * b)
        thi_out.extend(clamp(0.5 + v - (1.0 / 6.0) * v3, guard, 1.0 - guard) for v in (pa, pb, pc))
        dpwm0.extend(ref_dpwm(a, b, guard, 2))
        dpwm1.extend(ref_dpwm(a, b, guard, 3))
        dpwm2.extend(ref_dpwm(a, b, guard, 4))
        dpwm3.extend(ref_dpwm(a, b, guard, 5))

    spwm1_bi, spwm1_uni = [], []
    for mod in SPWM_1PH_MODS:
        m = clamp(mod, -1.0, 1.0)
        spwm1_bi.extend((clamp(0.5 + 0.5 * m, 0.05, 0.95), clamp(0.5 - 0.5 * m, 0.05, 0.95)))
        if m >= 0.0:
            spwm1_uni.extend((clamp(m, 0.05, 0.95), 0.05))
        else:
            spwm1_uni.extend((0.05, clamp(-m, 0.05, 0.95)))

    mp_clamp = [clamp(d, 0.08, 0.92) for d in MINPULSE_DUTIES]
    mp_snap = []
    for d in MINPULSE_DUTIES:
        if d < 0.08:
            mp_snap.append(0.0 if d < 0.04 else 0.08)
        elif d > 0.92:
            mp_snap.append(1.0 if d > 0.96 else 0.92)
        else:
            mp_snap.append(d)

    om_in, om_out, om_mi, om_reg = [], [], [], []
    for mag, ang in OVERMOD_CASES:
        a, b = mag * math.cos(ang), mag * math.sin(ang)
        oa, ob, mi, reg = ref_overmod(a, b)
        om_in.extend((a, b))
        om_out.extend((oa, ob))
        om_mi.append(mi)
        om_reg.append(reg)

    pfm_req = (120000.0, 120000.0, 210000.0, 70000.0, 150000.0, 150000.0)
    freq = 150000.0
    pfm_f, pfm_p = [], []
    for req in pfm_req:
        goal = clamp(req, 80000.0, 200000.0)
        diff = goal - freq
        if diff > 1000.0:
            freq += 1000.0
        elif diff < -1000.0:
            freq -= 1000.0
        else:
            freq = goal
        pfm_f.append(freq)
        pfm_p.append(1.0 / freq)

    dither_tri = []
    for step in range(10):
        idx = step % 8
        norm = (-1.0 + 2.0 * idx / 4.0) if idx < 4 else (1.0 - 2.0 * (idx - 4) / 4.0)
        dither_tri.append(clamp(100000.0 + 5000.0 * norm, 90000.0, 110000.0))

    dither_prbs = []
    state = 0x12345678
    for _ in range(10):
        state = (state ^ ((state << 13) & 0xFFFFFFFF)) & 0xFFFFFFFF
        state = (state ^ (state >> 17)) & 0xFFFFFFFF
        state = (state ^ ((state << 5) & 0xFFFFFFFF)) & 0xFFFFFFFF
        u16 = (state >> 16) & 0xFFFF
        norm = u16 * (2.0 / 65535.0) - 1.0
        dither_prbs.append(clamp(100000.0 + 5000.0 * norm, 90000.0, 110000.0))

    floats = {
        "angles": ANGLES,
        "ab_in": ab_in,
        "sv7": sv7,
        "sv5_min": sv5_min,
        "sv5_max": sv5_max,
        "spwm3": spwm3,
        "thi_out": thi_out,
        "dpwm0": dpwm0,
        "dpwm1": dpwm1,
        "dpwm2": dpwm2,
        "dpwm3": dpwm3,
        "spwm1_mods": SPWM_1PH_MODS,
        "spwm1_bi": spwm1_bi,
        "spwm1_uni": spwm1_uni,
        "mp_in": MINPULSE_DUTIES,
        "mp_clamp": mp_clamp,
        "mp_snap": mp_snap,
        "om_in": om_in,
        "om_out": om_out,
        "om_mi": om_mi,
        "pfm_req": pfm_req,
        "pfm_f": pfm_f,
        "pfm_p": pfm_p,
        "dither_tri": dither_tri,
        "dither_prbs": dither_prbs,
    }
    return {k: tuple(q(v) for v in vals) for k, vals in floats.items()}, tuple(om_reg)


def emit_floats(data, precision):
    ctype = "dpc_f32_t" if precision == "f32" else "dpc_f64_t"
    suffix = "f" if precision == "f32" else ""
    fmt = "{:.9e}" if precision == "f32" else "{:.17e}"
    lines = []
    for name, values in data.items():
        items = ", ".join(fmt.format(v) + suffix for v in values)
        lines.append(f"static const {ctype} dpc_b7_{name}_{precision}[{len(values)}] = {{{items}}};")
    return "\n".join(lines)


def render():
    f32_data, om_reg = compute("f32")
    f64_data, _ = compute("f64")
    regs = ", ".join(f"{r}u" for r in om_reg)
    return (
        "/* SPDX-License-Identifier: Apache-2.0 */\n"
        "/* 由 tools/dpck_tools/ref/L2/pe/b7.py 自动生成，请勿手工修改。 */\n"
        "#ifndef DPC_B7_VECTORS_H\n"
        "#define DPC_B7_VECTORS_H\n"
        '#include "L0/core/dpc_types.h"\n'
        f"static const uint16_t dpc_b7_om_region[{len(om_reg)}] = {{{regs}}};\n"
        + emit_floats(f32_data, "f32") + "\n"
        + "#if DPC_CFG_ENABLE_F64\n"
        + emit_floats(f64_data, "f64") + "\n"
        + "#endif\n"
        + "#endif\n"
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    content = render().encode("utf-8")
    if args.check:
        sys.path.insert(0, str(ROOT / "tools"))
        from dpck_tools.ref.verify_header import headers_match

        if not OUTPUT.is_file() or not headers_match(OUTPUT.read_text(encoding="utf-8"), content.decode("utf-8")):
            sys.exit(f"B7 golden vectors out of date: {OUTPUT.relative_to(ROOT).as_posix()}")
        print("DPCK B7 golden vectors up to date")
        return
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    OUTPUT.write_bytes(content)
    print(f"Wrote {OUTPUT.relative_to(ROOT).as_posix()}")


if __name__ == "__main__":
    main()
