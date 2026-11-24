# SPDX-License-Identifier: Apache-2.0
"""Cross-platform golden header verifier: exact structure + tight IEEE-754 ULP float tolerance.

Platform C math libraries (Windows UCRT vs. Linux glibc libm) may legally differ by 1-2 ULPs
on transcendental functions (sin/cos/atan2/exp). Byte-exact text comparison of .17e literals
causes false negatives across OSes while offering no extra algorithmic safety. This verifier
enforces 100% byte-identical non-numeric structure and tight IEEE-754 ULP bounds on floats.
"""

from __future__ import annotations

import math
import re
import struct

_FLOAT_RE = re.compile(r"[+-]?(?:\d+\.\d*|\.\d+|\d+)(?:[eE][+-]?\d+)?[fF]?")


def _f32_ulp_diff(a: float, b: float) -> int:
    ia = struct.unpack("<i", struct.pack("<f", a))[0]
    ib = struct.unpack("<i", struct.pack("<f", b))[0]
    if ia < 0:
        ia = 0x80000000 - ia
    if ib < 0:
        ib = 0x80000000 - ib
    return abs(ia - ib)


def _f64_ulp_diff(a: float, b: float) -> int:
    ia = struct.unpack("<q", struct.pack("<d", a))[0]
    ib = struct.unpack("<q", struct.pack("<d", b))[0]
    if ia < 0:
        ia = 0x8000000000000000 - ia
    if ib < 0:
        ib = 0x8000000000000000 - ib
    return abs(ia - ib)


def _literal_close(tok_a: str, tok_b: str, f32_ulps: int, f64_ulps: int) -> bool:
    if tok_a == tok_b:
        return True
    is_f32_a = tok_a.endswith(("f", "F"))
    is_f32_b = tok_b.endswith(("f", "F"))
    if is_f32_a != is_f32_b:
        return False
    # Integers (no decimal point and no exponent) must match exactly.
    has_float_syntax = any(ch in tok_a for ch in (".", "e", "E", "f", "F"))
    if not has_float_syntax:
        return False
    a = float(tok_a[:-1] if is_f32_a else tok_a)
    b = float(tok_b[:-1] if is_f32_b else tok_b)
    if not (math.isfinite(a) and math.isfinite(b)):
        return math.isnan(a) and math.isnan(b)
    if is_f32_a:
        if abs(a - b) <= 1.0e-7 and max(abs(a), abs(b)) <= 1.0e-6:
            return True
        return _f32_ulp_diff(a, b) <= f32_ulps
    if abs(a - b) <= 1.0e-15 and max(abs(a), abs(b)) <= 1.0e-14:
        return True
    return _f64_ulp_diff(a, b) <= f64_ulps


def headers_match(actual: str, expected: str, *, f32_ulps: int = 2, f64_ulps: int = 8) -> bool:
    """Return True if headers have identical structure and all float literals match within ULP bounds."""
    if actual == expected:
        return True
    actual_lines = actual.splitlines()
    expected_lines = expected.splitlines()
    if len(actual_lines) != len(expected_lines):
        return False
    for line_a, line_b in zip(actual_lines, expected_lines):
        if line_a == line_b:
            continue
        skel_a = _FLOAT_RE.sub("<NUM>", line_a)
        skel_b = _FLOAT_RE.sub("<NUM>", line_b)
        if skel_a != skel_b:
            return False
        nums_a = _FLOAT_RE.findall(line_a)
        nums_b = _FLOAT_RE.findall(line_b)
        if len(nums_a) != len(nums_b):
            return False
        for tok_a, tok_b in zip(nums_a, nums_b):
            if not _literal_close(tok_a, tok_b, f32_ulps, f64_ulps):
                return False
    return True
