# SPDX-License-Identifier: Apache-2.0
"""DPCK lightweight debug protocol, scope waveform viewer, FRA Bode analyzer, and param encoder."""

from .protocol import (
    DPC_DBG_MAGIC,
    DPC_DBG_TYPE_FRA,
    DPC_DBG_TYPE_PARAM,
    DPC_DBG_TYPE_SCOPE,
    DPC_DBG_VERSION,
    FraFrame,
    FraPoint,
    ParamFrame,
    ScopeFrame,
    crc16_ccitt,
    decode_frames,
    encode_fra_frame,
    encode_param_frame,
    encode_scope_frame,
)
from .plotter import analyze_bode, analyze_scope, bode_report, gain_crossings, render_bode_html, render_scope_html

__all__ = [
    "DPC_DBG_MAGIC",
    "DPC_DBG_TYPE_FRA",
    "DPC_DBG_TYPE_PARAM",
    "DPC_DBG_TYPE_SCOPE",
    "DPC_DBG_VERSION",
    "FraFrame",
    "FraPoint",
    "ParamFrame",
    "ScopeFrame",
    "analyze_bode",
    "analyze_scope",
    "bode_report",
    "gain_crossings",
    "crc16_ccitt",
    "decode_frames",
    "encode_fra_frame",
    "encode_param_frame",
    "encode_scope_frame",
    "render_bode_html",
    "render_scope_html",
]
