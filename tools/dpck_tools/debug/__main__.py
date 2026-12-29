# SPDX-License-Identifier: Apache-2.0
"""CLI entry point: python -m dpck_tools.debug {scope,fra,param}."""

import argparse
import csv
import json
from pathlib import Path
import struct
import sys

from .plotter import analyze_scope, bode_report, render_bode_html, render_scope_html
from .protocol import FraFrame, FraPoint, ParamFrame, ScopeFrame, decode_frames, encode_param_frame


def _load_scope_csv(path: Path, fs_hz: float, pre_trigger: int, decimation: int) -> ScopeFrame:
    with path.open("r", encoding="utf-8", newline="") as f:
        rows = list(csv.reader(f))
    if len(rows) < 2:
        raise ValueError("CSV has no data rows")
    # Skip header if first row is non-numeric
    try:
        [float(x) for x in rows[0]]
        data_rows = rows
    except ValueError:
        data_rows = rows[1:]
    ncols = len(data_rows[0])
    # If first column is sample_idx/time_s with >1 columns, drop col 0 when header indicates index/time
    start_col = 1 if (rows[0][0].lower() in ("idx", "index", "sample", "time", "time_s", "t_ms") and ncols > 1) else 0
    ch_cnt = ncols - start_col
    channels = [[float(r[start_col + c]) for r in data_rows] for c in range(ch_cnt)]
    return ScopeFrame(0, ch_cnt, len(data_rows), pre_trigger, decimation, fs_hz, 0.0, channels)


def _load_fra_csv(path: Path) -> FraFrame:
    pts = []
    with path.open("r", encoding="utf-8-sig", newline="") as f:
        reader = csv.reader(f)
        for row in reader:
            if not row or row[0].strip().startswith("#"):
                continue
            try:
                pts.append(FraPoint(float(row[0]), float(row[1]), float(row[2])))
            except (IndexError, ValueError) as exc:
                if not pts and row[0].strip().lower() in ("f", "frequency", "freq", "freq_hz", "frequency_hz", "frequency (hz)"):
                    continue
                raise ValueError(f"Invalid FRA data on CSV line {reader.line_num}") from exc
    if not pts:
        raise ValueError("No valid FRA rows (freq_hz,mag_db,phase_deg)")
    return FraFrame(0, pts)


def cmd_scope(args):
    src = Path(args.input)
    if src.suffix.lower() == ".csv":
        frame = _load_scope_csv(src, args.fs, args.pre_trigger, args.decimation)
    else:
        frames = [fr for fr in decode_frames(src.read_bytes()) if isinstance(fr, ScopeFrame)]
        if not frames:
            sys.exit(f"No valid SCOPE frame found in {src}")
        frame = frames[-1]
    names = [s.strip() for s in args.ch_names.split(",")] if args.ch_names else None
    stats = analyze_scope(frame, names)
    print(f"SCOPE frame: {frame.channel_count} ch x {frame.depth} pts, Fs={frame.fs_hz:g} Hz, "
          f"pre={frame.pre_trigger}, decim={frame.decimation}")
    for s in stats:
        print(f"  {s['name']:10s}: min={s['min']:+.5g}  max={s['max']:+.5g}  "
              f"mean={s['mean']:+.5g}  final={s['final']:+.5g}  vpp={s['vpp']:.5g}")
    if args.out_csv:
        out_csv = Path(args.out_csv)
        out_csv.parent.mkdir(parents=True, exist_ok=True)
        dt = max(1, frame.decimation) / max(frame.fs_hz, 1.0)
        with out_csv.open("w", encoding="utf-8", newline="") as f:
            w = csv.writer(f)
            w.writerow(["time_s", *(s["name"] for s in stats)])
            for i in range(frame.depth):
                w.writerow([f"{(i - frame.pre_trigger) * dt:.9g}", *(f"{frame.channels[c][i]:.7g}" for c in range(frame.channel_count))])
        print(f"Wrote CSV: {out_csv}")
    if args.out_html:
        out_html = Path(args.out_html)
        out_html.parent.mkdir(parents=True, exist_ok=True)
        out_html.write_text(render_scope_html(frame, names=names), encoding="utf-8")
        print(f"Wrote HTML waveform: {out_html}")


def cmd_fra(args):
    src = Path(args.input)
    if src.suffix.lower() == ".csv":
        frame = _load_fra_csv(src)
    else:
        frames = [fr for fr in decode_frames(src.read_bytes()) if isinstance(fr, FraFrame)]
        if not frames:
            sys.exit(f"No valid FRA frame found in {src}")
        frame = frames[-1]
    points = frame.points
    response = args.response or ("plant" if args.design_type else "loop")
    title = "DPCK FRA Bode Analysis"
    if args.design_type:
        from .synthesis import design_from_plant
        from ..design import format_c_struct
        if response != "plant" or args.fc is None or args.fs is None:
            raise ValueError("Compensator synthesis requires a plant sweep, --fc and --fs")
        cfg, target, points = design_from_plant(points, args.design_type, args.fc, args.fs, args.pm)
        response = "predicted"
        title = f"DPCK · {args.design_type} design at {args.fc:g} Hz · target {args.pm:g}°"
    elif args.fc is not None:
        raise ValueError("--fc requires --design-type")
    elif args.response is None:
        print("Assuming loop gain. For a power stage use --response plant.")
        title = "DPCK FRA · assumed loop gain"

    report = bode_report(points, response, args.fs)
    print(f"FRA Bode ({response}, {len(points)} pts, "
          f"{report['points'][0]['freq_hz']:g}..{report['points'][-1]['freq_hz']:g} Hz):")
    if args.design_type:
        report.update(target=target, controller=cfg)
        source = "interpolated" if target["interpolated"] else "sampled"
        print(f"  Plant ({source}) at {args.fc:g} Hz: {target['plant_db']:.3f} dB, "
              f"{target['plant_deg']:.3f} deg. Required boost: {target['boost_deg']:.3f} deg")
        print(f"  f32 loop at target: {target['loop_db']:.6f} dB, "
              f"phase reserve {target['phase_reserve_deg']:.3f} deg")
    if response == "plant":
        print("  Plant response only. No loop margins computed.")
    else:
        for msg in report["warnings"]:
            print(f"  WARNING: {msg}")
        for row in report["crossings"]:
            delay = row.get("pm_plus_one_sample_deg")
            extra = f", +1 sample: {delay:.2f} deg" if delay is not None else ""
            print(f"  {row['fc_hz']:.2f} Hz ({row['direction']}), "
                  f"Phase Margin: {row['phase_margin_deg']:.2f} deg{extra}")
        gm = report["first_crossing_summary"]["gain_margin_db"]
        print("  Gain Margin (first phase crossing): " + (f"{gm:.2f} dB" if gm is not None else "N/A in band"))
    if args.out_html:
        out_html = Path(args.out_html)
        out_html.parent.mkdir(parents=True, exist_ok=True)
        out_html.write_text(render_bode_html(points, title, response=response, fs=args.fs), encoding="utf-8")
        print(f"Wrote HTML Bode plot: {out_html}")
    if args.out_json:
        out_json = Path(args.out_json)
        out_json.parent.mkdir(parents=True, exist_ok=True)
        out_json.write_text(json.dumps(report, indent=2, allow_nan=False) + "\n", encoding="utf-8")
        print(f"Wrote FRA report: {out_json}")
    if args.design_type:
        name = "g_comp_2p2z_cfg" if args.design_type == "type2" else "g_comp_3p3z_cfg"
        print(format_c_struct(name, cfg))


def cmd_param(args):
    if args.mode == "encode":
        words = [struct.unpack("<I", struct.pack("<f", float(v)))[0] for v in args.f32]
        words.extend(int(v, 0) & 0xFFFFFFFF for v in args.u32)
        blob = encode_param_frame(args.id, words, seq=args.seq)
        if args.out:
            Path(args.out).write_bytes(blob)
            print(f"Wrote PARAM frame ({len(blob)} bytes, {len(words)} words): {args.out}")
        if args.emit_c:
            vals = ", ".join(f"0x{w:08X}u" for w in words)
            print(f"static const uint32_t dpc_param_words[{len(words)}] = {{ {vals} }};")
        if args.serial:
            try:
                import serial  # type: ignore
            except ImportError:
                sys.exit("pyserial is not installed; install pyserial to send over UART")
            with serial.Serial(args.serial, args.baud, timeout=1.0) as ser:
                ser.write(blob)
                print(f"Sent {len(blob)} bytes to {args.serial} @ {args.baud} baud")
        if not (args.out or args.emit_c or args.serial):
            print(blob.hex())
    else:
        frames = [fr for fr in decode_frames(Path(args.input).read_bytes()) if isinstance(fr, ParamFrame)]
        if not frames:
            sys.exit("No valid PARAM frame found")
        for fr in frames:
            print(f"PARAM seq={fr.seq} id={fr.param_id} words={len(fr.words)}:")
            for i, (w, fv) in enumerate(zip(fr.words, fr.as_floats())):
                print(f"  word[{i}] = 0x{w:08X}  (f32={fv:+.7g})")


def main():
    parser = argparse.ArgumentParser(prog="python -m dpck_tools.debug", description=__doc__)
    sub = parser.add_subparsers(dest="cmd", required=True)

    p_scope = sub.add_parser("scope", help="Parse SCOPE frame/CSV and render HTML waveform")
    p_scope.add_argument("input", help=".dpck binary frame or .csv file")
    p_scope.add_argument("--ch-names", help="Comma-separated channel names (e.g. Vout,IL)")
    p_scope.add_argument("--fs", type=float, default=100000.0, help="Sampling rate for CSV input [Hz]")
    p_scope.add_argument("--pre-trigger", type=int, default=0, help="Pre-trigger samples for CSV input")
    p_scope.add_argument("--decimation", type=int, default=1, help="Decimation factor for CSV input")
    p_scope.add_argument("--out-html", help="Output offline HTML waveform path")
    p_scope.add_argument("--out-csv", help="Output CSV path")
    p_scope.set_defaults(func=cmd_scope)

    p_fra = sub.add_parser("fra", help="Analyze FRA sweep and render Bode HTML (+ optional compensator synthesis)")
    p_fra.add_argument("input", help=".dpck binary frame or .csv (freq_hz,mag_db,phase_deg)")
    p_fra.add_argument("--out-html", help="Output offline HTML Bode path")
    p_fra.add_argument("--out-json", help="Machine-readable response and in-band crossings")
    p_fra.add_argument("--response", choices=("loop", "plant"),
                       help="Input data (default: loop, or plant with --design-type)")
    p_fra.add_argument("--design-type", choices=("type2", "type3"), help="Synthesize compensator from plant FRA")
    p_fra.add_argument("--fs", type=float, help="Control loop sampling rate [Hz]")
    p_fra.add_argument("--fc", type=float, help="Target crossover frequency [Hz]")
    p_fra.add_argument("--pm", type=float, default=55.0, help="Target phase margin [deg]")
    p_fra.set_defaults(func=cmd_fra)

    p_param = sub.add_parser("param", help="Encode/decode dpc_param_shadow PARAM frames")
    p_param.add_argument("mode", choices=("encode", "decode"))
    p_param.add_argument("input", nargs="?", help="Input .dpck file (for decode)")
    p_param.add_argument("--id", type=int, default=0, help="Parameter block ID")
    p_param.add_argument("--seq", type=int, default=0, help="Sequence number")
    p_param.add_argument("--f32", nargs="*", default=[], help="Float32 values to pack")
    p_param.add_argument("--u32", nargs="*", default=[], help="Uint32 values to pack (dec or 0x hex)")
    p_param.add_argument("--out", help="Output .dpck file")
    p_param.add_argument("--emit-c", action="store_true", help="Print C uint32_t initializer array")
    p_param.add_argument("--serial", help="Optional serial port (e.g. COM3)")
    p_param.add_argument("--baud", type=int, default=115200, help="Serial baud rate")
    p_param.set_defaults(func=cmd_param)

    args = parser.parse_args()
    try:
        args.func(args)
    except (ValueError, ArithmeticError) as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    main()
