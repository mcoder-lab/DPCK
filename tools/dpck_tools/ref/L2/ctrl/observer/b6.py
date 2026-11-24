# SPDX-License-Identifier: Apache-2.0
"""Independent B6 physical oracles: bilinear quadrature, DOB, Luenberger, EKF, relay."""

import argparse
import math
from pathlib import Path
import struct
import sys

ROOT = Path(__file__).resolve().parents[6]
OUTPUT = ROOT / "test/golden/L2/ctrl/observer/dpc_b6_vectors.h"
COUNT = 32
TS = 0.0001
OMEGA = 314.0


def f32(value):
    return struct.unpack("<f", struct.pack("<f", value))[0]


def reference(precision):
    values = {}
    sine = [math.sin(math.tau*50.0*i*TS) for i in range(COUNT)]
    values["input"] = sine
    step = OMEGA*TS
    q = 0.5*step
    damping = q
    q2 = q*q
    inv = 1.0/(1.0+damping+q2)
    aa = (1.0-damping-q2)*inv
    ab = -2.0*q*inv
    ba = 2.0*q*inv
    bb = (1.0+damping-q2)*inv
    au = damping*inv
    bu = damping*q*inv
    x, y, previous = 0.0, 0.0, 0.0
    alphas, betas = [], []
    for sample in sine:
        summation = previous+sample
        x, y = aa*x+ab*y+au*summation, ba*x+bb*y+bu*summation
        previous = sample
        alphas.append(x)
        betas.append(y)
    values["sogi_alpha"] = alphas
    values["sogi_beta"] = betas

    # Predict y using known first-order model, then compare the independent
    # augmented-state residual observer to the native C code.
    plant, xhat, disturbance = 0.0, 0.0, 0.0
    outputs, xhats, ds = [], [], []
    for i in range(COUNT):
        applied = 0.2 if i >= 16 else 0.0
        plant = 0.8*plant+0.2*(applied+0.5)
        predict = 0.8*xhat+0.2*(applied+disturbance)
        residual = plant-predict
        xhat = predict+0.5*residual
        disturbance = max(-2.0, min(2.0, disturbance+0.2*residual/0.2))
        outputs.append(plant)
        xhats.append(xhat)
        ds.append(disturbance)
    values["dob_measured"] = outputs
    values["dob_xhat"] = xhats
    values["dob_disturbance"] = ds

    # Generic discrete Luenberger x+ = A x + B u + L(y-Cx)
    state1 = state2 = 0.0
    one, two, measured = [], [], []
    for i in range(COUNT):
        sensed = 0.2+0.01*i
        state1, state2 = 0.9*state1+0.1*0.1+0.5*(sensed-state1), 0.8*state2+0.1*0.1
        one.append(state1)
        two.append(state2)
        measured.append(sensed)
    values["luenberger_input"] = measured
    values["luenberger_x1"] = one
    values["luenberger_x2"] = two

    # Constant-velocity angle Kalman tracker, angle wrapping is explicit.
    theta, omega = 0.0, 0.0
    p11, p12, p22 = 0.01, 0.0, 50.0
    values["ekf_measured"] = []
    values["ekf_theta"] = []
    values["ekf_omega"] = []
    for i in range(COUNT):
        angle = 0.5 + 0.002*i
        predicted = (theta+TS*omega) % math.tau
        c11 = p11+2.0*TS*p12+TS*TS*p22+0.001
        c12 = p12+TS*p22
        c22 = p22+50.0
        innovation = (angle-predicted+math.pi) % math.tau-math.pi
        k1 = c11/(c11+0.01)
        k2 = c12/(c11+0.01)
        theta = (predicted+k1*innovation) % math.tau
        omega = max(-1000.0, min(1000.0, omega+k2*innovation))
        p11, p12, p22 = (1.0-k1)*c11, (1.0-k1)*c12, c22-k2*c12
        values["ekf_measured"].append(angle)
        values["ekf_theta"].append(theta)
        values["ekf_omega"].append(omega)
    if precision == "f32":
        values = {key: [f32(value) for value in group] for key, group in values.items()}
    return values


def encoded(name, values, precision):
    number = "dpc_f32_t" if precision == "f32" else "dpc_f64_t"
    suffix = "f" if precision == "f32" else ""
    digits = ".9e" if precision == "f32" else ".17e"
    lines = [f"static const {number} dpc_b6_{name}_{precision}[] = {{"]
    for pos in range(0, len(values), 4):
        line = ", ".join(format(x, digits)+suffix for x in values[pos:pos+4])
        lines.append("    "+line+",")
    lines.append("};")
    return "\n".join(lines)


def render():
    lines = ["/* SPDX-License-Identifier: Apache-2.0 */",
             "/* 独立 Python 黄金参考：tools/dpck_tools/ref/L2/ctrl/observer/b6.py */",
             "#ifndef DPC_B6_VECTORS_H",
             "#define DPC_B6_VECTORS_H",
             '#include "L0/core/dpc_types.h"']
    for prec in ("f32", "f64"):
        if prec == "f64":
            lines.append("#if DPC_CFG_ENABLE_F64")
        for name, vec in reference(prec).items():
            lines.append(encoded(name, vec, prec))
        if prec == "f64":
            lines.append("#endif")
    return "\n\n".join(lines)+"\n#endif\n"


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--check", action="store_true")
    args = ap.parse_args()
    expected = render()
    if args.check:
        sys.path.insert(0, str(ROOT / "tools"))
        from dpck_tools.ref.verify_header import headers_match

        if not OUTPUT.is_file() or not headers_match(OUTPUT.read_text(encoding="utf8"), expected):
            sys.exit("B6 independent oracle vectors absent or stale")
        print("B6 independent Python vectors verified")
    else:
        OUTPUT.parent.mkdir(parents=True, exist_ok=True)
        OUTPUT.write_text(expected, encoding="utf8", newline="\n")
        print("B6 golden vectors generated", OUTPUT.relative_to(ROOT))


if __name__ == "__main__":
    main()
