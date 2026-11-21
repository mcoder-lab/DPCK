# SPDX-License-Identifier: Apache-2.0
"""CLI entry point: python -m dpck_tools.debug {scope,fra,param}."""

import argparse
import csv
from pathlib import Path
import struct
import sys

from .plotter import analyze_bode, analyze_scope, render_bode_html, render_scope_html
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
    with path.open("r", encoding="utf-8", newline="") as f:
        reader = csv.reader(f)
        for row in reader:
            if not row or row[0].strip().startswith("#"):
                continue
            try:
                pts.append(FraPoint(float(row[0]), float(row[1]), float(row[2])))
            except ValueError:
                continue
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
    summary = analyze_bode(frame.points)
    print(f"FRA Bode ({summary['point_count']} pts, {summary['f_min_hz']:g}..{summary['f_max_hz']:g} Hz):")
    print(f"  Crossover fc   : {summary['fc_hz']:.2f} Hz" if summary["fc_hz"] else "  Crossover fc   : N/A")
    print(f"  Phase Margin   : {summary['phase_margin_deg']:.2f} deg" if summary["phase_margin_deg"] is not None else "  Phase Margin   : N/A")
    print(f"  Gain Margin    : {summary['gain_margin_db']:.2f} dB" if summary["gain_margin_db"] is not None else "  Gain Margin    : N/A")
    if args.out_html:
        out_html = Path(args.out_html)
        out_html.parent.mkdir(parents=True, exist_ok=True)
        out_html.write_text(render_bode_html(frame.points), encoding="utf-8")
        print(f"Wrote HTML Bode plot: {out_html}")
    if args.design_type and args.fc and args.fs:
        from dpck_tools.design.compensator import design_type2_2p2z, design_type3_3p3z, format_c_struct
        pts = sorted(frame.points, key=lambda p: p.freq_hz)
        nearest = min(pts, key=lambda p: abs(p.freq_hz - args.fc))
        comp_gain_db = -nearest.mag_db
        boost_deg = args.pm - nearest.phase_deg - 90.0
        # Normalize boost into valid K-factor range if plant phase wrapped near -180..0
        if boost_deg <= 1.0:
            boost_deg = 45.0
        print(f"\nSynthesizing {args.design_type} at fc={args.fc:g} Hz from plant "
              f"({nearest.mag_db:.2f} dB, {nearest.phase_deg:.2f} deg -> boost={boost_deg:.2f} deg):")
        if args.design_type == "type2":
            boost_clamped = min(boost_deg, 85.0)
            res = design_type2_2p2z(args.fc, boost_clamped, comp_gain_db, args.fs)
            print(format_c_struct("g_comp_2p2z_cfg", res))
        else:
            boost_clamped = min(boost_deg, 165.0)
            res = design_type3_3p3z(args.fc, boost_clamped, comp_gain_db, args.fs)
            print(format_c_struct("g_comp_3p3z_cfg", res))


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
    args.func(args)


if __name__ == "__main__":
    main()
