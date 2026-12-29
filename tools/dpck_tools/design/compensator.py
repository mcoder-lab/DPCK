# SPDX-License-Identifier: Apache-2.0
"""Offline synthesis of PI, K-factor Type II (2P2Z), Type III (3P3Z), PR and Notch compensators."""

import argparse
import cmath
import math


def _poly_mul(a, b):
    out = [0.0] * (len(a) + len(b) - 1)
    for i, ca in enumerate(a):
        for j, cb in enumerate(b):
            out[i + j] += ca * cb
    return out


def _poly_pow(base, exp):
    res = [1.0]
    for _ in range(exp):
        res = _poly_mul(res, base)
    return res


def _tustin_prewarp(num_s, den_s, fs, f_warp):
    """Discretize H(s)=sum(num_s[m]*s^m)/sum(den_s[m]*s^m) via pre-warped Tustin."""
    if fs <= 0.0 or f_warp <= 0.0 or f_warp >= 0.49 * fs:
        raise ValueError("Require 0 < f_warp < 0.49 * fs")
    order = max(len(num_s), len(den_s)) - 1
    kw = (2.0 * math.pi * f_warp) / math.tan(math.pi * f_warp / fs)

    def map_poly(coeffs):
        acc = [0.0] * (order + 1)
        for m, c in enumerate(coeffs):
            if c == 0.0:
                continue
            term = _poly_mul(_poly_pow([1.0, -1.0], m), _poly_pow([1.0, 1.0], order - m))
            scale = c * (kw ** m)
            for k, v in enumerate(term):
                acc[k] += scale * v
        return acc

    b = map_poly(num_s)
    a = map_poly(den_s)
    if abs(a[0]) < 1e-18:
        raise ValueError("Degenerate denominator in Tustin transform")
    a0 = a[0]
    return [v / a0 for v in b], [v / a0 for v in a[1:]]


def eval_discrete_frf(b, a, freq_hz, fs):
    """Evaluate H(z) = sum(b[k] z^-k) / (1 + sum(a[k-1] z^-k)) at freq_hz."""
    z_inv = cmath.exp(-1j * 2.0 * math.pi * freq_hz / fs)
    num = sum(c * (z_inv ** k) for k, c in enumerate(b))
    den = 1.0 + sum(c * (z_inv ** (k + 1)) for k, c in enumerate(a))
    h = num / den
    mag_db = 20.0 * math.log10(max(abs(h), 1e-30))
    phase_deg = math.degrees(cmath.phase(h))
    return mag_db, phase_deg


def design_pi_rl(r_ohm, l_henry, bw_hz, ts, out_min, out_max):
    """Zero-pole cancellation current-loop PI for first-order RL plant (1/(sL+R))."""
    if r_ohm < 0.0 or l_henry <= 0.0 or bw_hz <= 0.0 or ts <= 0.0:
        raise ValueError("Invalid RL or bandwidth parameter")
    if bw_hz >= 0.25 / ts:
        raise ValueError("Bandwidth exceeds 0.25 * fs Nyquist safety limit")
    if out_min >= out_max:
        raise ValueError("Require out_min < out_max")
    wc = 2.0 * math.pi * bw_hz
    return {
        "type": "dpc_pi_cfg_f32_t",
        "kp": wc * l_henry,
        "ki": wc * r_ohm,
        "ts": ts,
        "out_min": out_min,
        "out_max": out_max,
    }


def design_type2_2p2z(f_c, phase_boost_deg, gain_at_fc_db, fs, out_min=0.0, out_max=0.95):
    """K-factor Type II (2P2Z) compensator with exact gain & phase boost at f_c."""
    if not (0.0 < phase_boost_deg < 88.0):
        raise ValueError("Type II phase boost must lie in (0, 88) deg")
    if out_min >= out_max:
        raise ValueError("Require out_min < out_max")
    wc = 2.0 * math.pi * f_c
    boost = math.radians(phase_boost_deg)
    k = math.tan(0.25 * math.pi + 0.5 * boost)
    wz = wc / k
    wp = wc * k
    gain = 10.0 ** (gain_at_fc_db / 20.0)
    ki = gain * wc / k
    b, a = _tustin_prewarp([ki, ki / wz], [0.0, 1.0, 1.0 / wp], fs, f_c)
    mag_db, phase_deg = eval_discrete_frf(b, a, f_c, fs)
    return {
        "type": "dpc_2p2z_cfg_f32_t",
        "b": b,
        "a": a,
        "out_min": out_min,
        "out_max": out_max,
        "meta": {
            "f_c": f_c,
            "f_z": wz / (2.0 * math.pi),
            "f_p": wp / (2.0 * math.pi),
            "k_factor": k,
            "verified_gain_db": mag_db,
            "verified_phase_deg": phase_deg,
        },
    }


def design_type3_3p3z(f_c, phase_boost_deg, gain_at_fc_db, fs, out_min=0.0, out_max=0.95):
    """K-factor Type III (3P3Z) compensator with exact gain & phase boost at f_c."""
    if not (0.0 < phase_boost_deg < 170.0):
        raise ValueError("Type III phase boost must lie in (0, 170) deg")
    if out_min >= out_max:
        raise ValueError("Require out_min < out_max")
    wc = 2.0 * math.pi * f_c
    boost = math.radians(phase_boost_deg)
    sqrt_k = math.tan(0.25 * math.pi + 0.25 * boost)
    wz = wc / sqrt_k
    wp = wc * sqrt_k
    gain = 10.0 ** (gain_at_fc_db / 20.0)
    ki = gain * wc / (sqrt_k * sqrt_k)
    num_s = [ki, 2.0 * ki / wz, ki / (wz * wz)]
    den_s = [0.0, 1.0, 2.0 / wp, 1.0 / (wp * wp)]
    b, a = _tustin_prewarp(num_s, den_s, fs, f_c)
    mag_db, phase_deg = eval_discrete_frf(b, a, f_c, fs)
    return {
        "type": "dpc_3p3z_cfg_f32_t",
        "b": b,
        "a": a,
        "out_min": out_min,
        "out_max": out_max,
        "meta": {
            "f_c": f_c,
            "f_z": wz / (2.0 * math.pi),
            "f_p": wp / (2.0 * math.pi),
            "k_factor": sqrt_k * sqrt_k,
            "verified_gain_db": mag_db,
            "verified_phase_deg": phase_deg,
        },
    }


def design_pr(kp, kr, f0_hz, wc_rad, fs, out_min, out_max):
    """Build DPCK quasi-PR configuration struct parameters."""
    if kp < 0.0 or kr < 0.0 or f0_hz <= 0.0 or wc_rad <= 0.0 or fs <= 0.0 or out_min >= out_max:
        raise ValueError("Invalid PR parameters")
    return {
        "type": "dpc_pr_cfg_f32_t",
        "kp": kp,
        "kr": kr,
        "omega": 2.0 * math.pi * f0_hz,
        "bandwidth": wc_rad,
        "ts": 1.0 / fs,
        "out_min": out_min,
        "out_max": out_max,
    }


def design_notch(f0_hz, bw_hz, fs):
    """Build DPCK second-order notch filter configuration."""
    if f0_hz <= 0.0 or bw_hz <= 0.0 or f0_hz >= 0.45 * fs:
        raise ValueError("Invalid notch filter parameters")
    return {
        "type": "dpc_notch_cfg_f32_t",
        "f0": f0_hz,
        "bandwidth": bw_hz,
        "ts": 1.0 / fs,
    }


def _fmt_f32(val):
    # Nine significant decimal digits round-trip every finite binary32 value.
    return f"{val:.8e}f"


def format_c_struct(var_name, cfg):
    """Emit DPCK-compliant C99 static const initializer for a designed compensator."""
    ctype = cfg["type"]
    if ctype in ("dpc_2p2z_cfg_f32_t", "dpc_3p3z_cfg_f32_t"):
        bs = ", ".join(_fmt_f32(v) for v in cfg["b"])
        as_ = ", ".join(_fmt_f32(v) for v in cfg["a"])
        return (
            f"static const {ctype} {var_name} =\n"
            f"{{\n"
            f"    {{{bs}}},\n"
            f"    {{{as_}}},\n"
            f"    {_fmt_f32(cfg['out_min'])},\n"
            f"    {_fmt_f32(cfg['out_max'])},\n"
            f"}};\n"
        )
    fields = [(k, v) for k, v in cfg.items() if k not in ("type", "meta")]
    body = ",\n".join(f"    {_fmt_f32(v)}" for _, v in fields)
    return f"static const {ctype} {var_name} =\n{{\n{body},\n}};\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--kind", choices=("pi", "2p2z", "3p3z"), required=True)
    parser.add_argument("--name", default="comp_cfg")
    parser.add_argument("--fs", type=float, default=100000.0)
    parser.add_argument("--fc", type=float, default=2000.0)
    parser.add_argument("--boost", type=float, default=60.0)
    parser.add_argument("--gain-db", type=float, default=10.0)
    parser.add_argument("--r", type=float, default=0.5)
    parser.add_argument("--l", type=float, default=1e-3)
    parser.add_argument("--out-min", type=float, default=0.0)
    parser.add_argument("--out-max", type=float, default=0.95)
    args = parser.parse_args()
    if args.kind == "pi":
        cfg = design_pi_rl(args.r, args.l, args.fc, 1.0 / args.fs, args.out_min, args.out_max)
    elif args.kind == "2p2z":
        cfg = design_type2_2p2z(args.fc, args.boost, args.gain_db, args.fs, args.out_min, args.out_max)
    else:
        cfg = design_type3_3p3z(args.fc, args.boost, args.gain_db, args.fs, args.out_min, args.out_max)
    print(format_c_struct(args.name, cfg))


if __name__ == "__main__":
    main()
