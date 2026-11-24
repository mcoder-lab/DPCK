# SPDX-License-Identifier: Apache-2.0
"""Independent B5 measurement/protection physical recurrence and synchronized-DFT oracle."""
import argparse
import math
from pathlib import Path
import struct
import sys

ROOT = Path(__file__).resolve().parents[5]
OUTPUT = ROOT / "test/golden/L2/pe/dpc_b5_vectors.h"

SAMPLES = (1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0)
POWER = (100.0, -50.0, 200.0, 0.0, -300.0, 400.0, -100.0, 50.0)
CURRENT = (0.0, 2.0, 2.0, 0.0, 2.0, 2.0, 2.0, 0.0)
RATIO = (0.1, 0.2, 0.4, 0.6, 0.8, 0.9)
TEMPS = (40.0, 50.0, 60.0, 75.0, 90.0, 100.0, 120.0)
PERIOD = 64


def f32(x):
    return struct.unpack("<f", struct.pack("<f", x))[0]


def q(value, precision):
    return f32(value) if precision == "f32" else value


def vectors(precision):
    values = {
        "samples": SAMPLES,
        "power": POWER,
        "current": CURRENT,
        "ratio": RATIO,
        "temps": TEMPS,
    }
    values["rms_window"] = tuple(
        math.sqrt(sum(x*x for x in SAMPLES[i-3:i+1])/4.0)
        for i in range(3, len(SAMPLES))
    )
    values["rms_cycle"] = tuple(
        math.sqrt(sum(x*x for x in SAMPLES[i:i+4])/4.0)
        for i in range(0, len(SAMPLES), 4)
    )
    joule = 0.0
    energy = []
    for watt in POWER:
        joule += watt * 0.1
        energy.append(joule)
    values["energy_j"] = tuple(energy)
    heat = 0.0
    tripped = False
    used = []
    for amp in CURRENT:
        if not tripped:
            heat = min(1.0, heat * 0.9 + max(amp*amp - 1.0, 0.0)*0.1)
            if heat >= 1.0:
                tripped = True
        used.append(heat)
    values["i2t_heat"] = tuple(used)
    values["ntc_c"] = tuple(140.0-200.0*x for x in RATIO)
    values["derate"] = tuple(
        1.0 if x <= 50.0 else (0.2 if x >= 100.0 else 1.0-0.8*(x-50.0)/50.0)
        for x in TEMPS
    )
    signal = tuple(math.sin(math.tau*k/PERIOD)+
                   0.25*math.sin(3.0*math.tau*k/PERIOD)
                   for k in range(PERIOD))
    values["thd_input"] = signal
    def magnitude(bin_index):
        real = sum(v*math.cos(math.tau*bin_index*i/PERIOD) for i, v in enumerate(signal))
        imag = -sum(v*math.sin(math.tau*bin_index*i/PERIOD) for i, v in enumerate(signal))
        return math.hypot(real, imag)
    fundamental = magnitude(1)
    values["thd_expected"] = (math.sqrt(sum(magnitude(i)**2 for i in range(2,5))) / fundamental,)
    return {name: tuple(q(v, precision) for v in data) for name, data in values.items()}


def encode(values, precision):
    lines = []
    for key, data in values.items():
        lines.append(f"static const dpc_{precision}_t dpc_b5_{key}_{precision}[] = {{")
        for start in range(0, len(data), 4):
            vals = data[start:start+4]
            digits = ".9e" if precision == "f32" else ".17e"
            suffix = "f" if precision == "f32" else ""
            lines.append("    " + ", ".join(format(x, digits) + suffix for x in vals) + ",")
        lines.append("};")
    return "\n".join(lines)


def render():
    return ("/* SPDX-License-Identifier: Apache-2.0 */\n"
            "/* 自动生成：tools/dpck_tools/ref/L2/pe/b5.py，禁止手工修改。 */\n"
            "#ifndef DPC_B5_VECTORS_H\n#define DPC_B5_VECTORS_H\n"
            "#include \"L0/core/dpc_types.h\"\n\n"
            + encode(vectors("f32"), "f32") + "\n\n"
            "#if DPC_CFG_ENABLE_F64\n"
            + encode(vectors("f64"), "f64") + "\n#endif\n#endif\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    source = render()
    if args.check:
        sys.path.insert(0, str(ROOT / "tools"))
        from dpck_tools.ref.verify_header import headers_match

        if not OUTPUT.exists() or not headers_match(OUTPUT.read_text(encoding="utf8"), source):
            sys.exit("B5 golden vectors missing or stale")
        print("B5 independent physical golden vectors match")
    else:
        OUTPUT.parent.mkdir(parents=True, exist_ok=True)
        OUTPUT.write_text(source, encoding="utf8", newline="\n")
        print("Generated", OUTPUT.relative_to(ROOT))


if __name__ == "__main__":
    main()
