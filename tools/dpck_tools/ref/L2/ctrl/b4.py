# SPDX-License-Identifier: Apache-2.0
"""B4 controller/reference independent discrete recurrence oracle and golden vectors."""

import argparse
import math
from pathlib import Path
import struct
import sys

ROOT = Path(__file__).resolve().parents[5]
OUTPUT = ROOT / "test/golden/L2/ctrl/dpc_b4_vectors.h"
REF = (0.0, 0.5, 1.0, 1.0, -0.5, -1.0, 0.0, 0.25, 0.0, 0.75, -0.25, 0.0)
MEAS = (0.0, 0.25, 0.5, 0.8, 0.0, -0.4, 0.1, 0.2, 0.0, 0.25, 0.1, -0.1)


def clamp(value, lower, upper):
    return min(max(value, lower), upper)


def f32(value):
    return struct.unpack("<f", struct.pack("<f", value))[0]


def q(value, precision):
    return f32(value) if precision == "f32" else value


def lit(value, precision):
    return (format(value, ".9e") + "f" if precision == "f32"
            else format(value, ".17e"))


def filter_run(numerator, denominator, values, precision, lower=-1.0e6, upper=1.0e6):
    """Direct-form II-transposed from first principles; not the C implementation."""
    z1 = z2 = 0.0
    y = []
    b0, b1, b2 = numerator
    a1, a2 = denominator
    for x in values:
        x = q(x, precision)
        out = q(clamp(b0*x+z1, lower, upper), precision)
        z1 = q(b1*x-a1*out+z2, precision)
        z2 = q(b2*x-a2*out, precision)
        y.append(out)
    return y


def pr_section(ts, kr, omega, bandwidth):
    h = 2.0 / ts
    w2 = omega * omega
    k = 2.0 * bandwidth * h
    inv = 1.0 / (h*h+k+w2)
    a1 = 2.0*(w2-h*h)*inv
    a2 = (h*h-k+w2)*inv
    peak = kr*k*inv
    return (peak, 0.0, -peak), (a1, a2)


def reference(precision):
    names = ("pid", "pi_backcalc", "gainsched_kp", "gainsched_ki", "ff", "adrc",
             "repetitive", "deadbeat", "smc", "sinegen", "scurve", "p2z", "p3z",
             "prbank", "notch")
    out = {name: [] for name in names}
    pid_integ = pid_deriv = pid_prev = 0.0
    pi_integ = 0.0
    rep_memory = [0.0] * 4
    adrc_z1 = adrc_z2 = adrc_applied = 0.0
    smc_integ = 0.0
    pos = vel = accel = 0.0
    d2 = [0.0, 0.0]
    d3 = [0.0, 0.0, 0.0]
    notch_nu, notch_de = notch_coeff(0.001, 20.0, 0.01, 0.1)
    notch_y = filter_run(notch_nu, notch_de, REF, precision)
    pr0 = pr_section(0.001, 1.0, 100.0, 10.0)
    pr1 = pr_section(0.001, 0.5, 300.0, 20.0)
    pr0_y = filter_run(*pr0, REF, precision)
    pr1_y = filter_run(*pr1, REF, precision)
    for i, (ref0, measurement0) in enumerate(zip(REF, MEAS)):
        r = q(ref0, precision)
        m = q(measurement0, precision)
        error = q(r - m, precision)
        p = q(2.0*(0.5*r-m), precision)
        derivative = q((0.2/0.3)*pid_deriv-(0.2/0.3)*(m-pid_prev), precision)
        candidate = q(pid_integ+0.1*error, precision)
        raw = p+candidate+derivative
        limited = q(clamp(raw,-2.0,2.0), precision)
        if (-2.0<=raw<=2.0) or (raw>2.0 and error<0) or (raw<-2.0 and error>0):
            pid_integ=candidate
        pid_prev=m
        pid_deriv=derivative
        out["pid"].append(limited)

        pi_candidate=q(pi_integ + 0.05*error, precision)
        pi_raw = 1.5*error+pi_candidate
        pi_limited=q(clamp(pi_raw, -1.0, 1.0),precision)
        pi_integ=q(pi_candidate+0.5*(pi_limited-pi_raw),precision)
        out["pi_backcalc"].append(pi_limited)

        weight=clamp(r,0.0,1.0)
        out["gainsched_kp"].append(q(0.1+weight, precision))
        out["gainsched_ki"].append(q(0.2+0.6*weight, precision))
        out["ff"].append(q(clamp(r+0.5*m+0.25*error+0.1, -1.0, 1.0),precision))
        adrc_residual=m-adrc_z1
        adrc_z1=q(adrc_z1+0.01*(adrc_z2+adrc_applied+20.0*adrc_residual),precision)
        adrc_z2=q(adrc_z2+0.01*100.0*adrc_residual,precision)
        adrc_cmd=q(clamp(3.0*(r-adrc_z1)-adrc_z2,-2.0,2.0),precision)
        adrc_applied=q(0.8*adrc_cmd,precision)
        out["adrc"].append(adrc_cmd)

        ri=i%4
        learned=q(clamp(0.5*rep_memory[ri]+0.2*error, -1.0,1.0),precision)
        rep_memory[ri]=learned
        out["repetitive"].append(learned)
        out["deadbeat"].append(q(clamp((r-0.5*m)*4.0, -2.0, 2.0),precision))
        smc_candidate=q(clamp(smc_integ+0.1*error,-1000.0,1000.0),precision)
        surface=error+0.2*smc_candidate
        raw_smc=0.5*surface+0.3*clamp(surface*2.0,-1.0,1.0)
        lim_smc=q(clamp(raw_smc,-1.0,1.0),precision)
        if (-1.0<=raw_smc<=1.0) or (raw_smc>1.0 and error<0) or (raw_smc<-1.0 and error>0):
            smc_integ=smc_candidate
        out["smc"].append(lim_smc)

        phase=q((i*math.tau*25.0*0.001) % math.tau,precision)
        out["sinegen"].append(q(0.1+2.0*math.sin(phase),precision))
        target=1.0 if i<6 else -0.5
        delta=target-pos
        wanted_vel=clamp(delta*10.0,-1.0,1.0)
        wanted_acc=clamp((wanted_vel-vel)*10.0,-2.0,2.0)
        accel=q(clamp(accel+clamp(wanted_acc-accel,-1.0,1.0),-2.0,2.0),precision)
        vel=q(clamp(vel+0.1*accel,-1.0,1.0),precision)
        following=q(pos+0.1*vel,precision)
        if (delta>=0 and following>=target) or (delta<0 and following<=target):
            pos=q(target,precision)
            vel=accel=0.0
        else:
            pos=following
        out["scurve"].append(pos)
        x=error
        y2=q(clamp(0.5*x+d2[0],-1.0,1.0),precision)
        d2=q_state([0.25*x+0.5*y2+d2[1], 0.1*x-0.1*y2],precision)
        out["p2z"].append(y2)
        y3=q(clamp(0.25*x+d3[0],-1.0,1.0),precision)
        d3=q_state([0.125*x+0.4*y3+d3[1], 0.0625*x-0.1*y3+d3[2],
                    0.03125*x+0.02*y3],precision)
        out["p3z"].append(y3)
        out["prbank"].append(q(clamp(0.5*r+pr0_y[i]+pr1_y[i], -1.0,1.0),precision))
        out["notch"].append(notch_y[i])
    return out


def q_state(values, precision):
    return [q(value,precision) for value in values]


def notch_coeff(ts, frequency, zero_damping, pole_damping):
    omega=math.tau*frequency
    h=2.0/ts
    h2=h*h
    w2=omega*omega
    numerator=2.0*zero_damping*omega*h
    denominator=2.0*pole_damping*omega*h
    inv=1.0/(h2+denominator+w2)
    return ((h2+numerator+w2)*inv, 2.0*(w2-h2)*inv,
            (h2-numerator+w2)*inv), (2.0*(w2-h2)*inv,
                                      (h2-denominator+w2)*inv)


def render_precision(precision):
    lines=[]
    for name, values in (("ref",REF),("meas",MEAS),
                         *reference(precision).items()):
        lines.append(f"static const dpc_{precision}_t dpc_b4_{name}_{precision}[] = {{")
        for i in range(0,len(values),4):
            lines.append("    "+", ".join(lit(q(v,precision),precision) for v in values[i:i+4])+",")
        lines.append("};")
    return "\n".join(lines)


def render():
    return "\n".join([
        "/* SPDX-License-Identifier: Apache-2.0 */",
        "/* 自动生成：tools/dpck_tools/ref/L2/ctrl/b4.py，禁止手工修改。 */",
        "#ifndef DPC_B4_VECTORS_H",
        "#define DPC_B4_VECTORS_H",
        '#include "L0/core/dpc_types.h"',
        "",
        render_precision("f32"),
        "",
        "#if DPC_CFG_ENABLE_F64",
        render_precision("f64"),
        "#endif",
        "#endif",
        "",
    ])


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check",action="store_true")
    args=parser.parse_args()
    expected=render()
    if args.check:
        sys.path.insert(0, str(ROOT / "tools"))
        from dpck_tools.ref.verify_header import headers_match

        if not OUTPUT.is_file() or not headers_match(OUTPUT.read_text(encoding="utf8"), expected):
            sys.exit("B4 controller golden vectors missing or stale")
        print("B4 independent controller reference vectors match")
    else:
        OUTPUT.parent.mkdir(parents=True,exist_ok=True)
        OUTPUT.write_text(expected,encoding="utf8",newline="\n")
        print(f"Generated {OUTPUT.relative_to(ROOT)}")


if __name__=="__main__":
    main()
