# SPDX-License-Identifier: Apache-2.0
"""Binary 32-bit word-framed protocol matching examples/common/dpc_dbg_proto.h."""

from dataclasses import dataclass
import math
import struct
from typing import List, Sequence, Union

DPC_DBG_MAGIC = 0x4450434B
DPC_DBG_VERSION = 1
DPC_DBG_HDR_WORDS = 4

DPC_DBG_TYPE_SCOPE = 1
DPC_DBG_TYPE_FRA = 2
DPC_DBG_TYPE_PARAM = 3


@dataclass
class ScopeFrame:
    seq: int
    channel_count: int
    depth: int
    pre_trigger: int
    decimation: int
    fs_hz: float
    trigger_level: float
    channels: List[List[float]]  # shape [channel_count][depth]


@dataclass
class FraPoint:
    freq_hz: float
    mag_db: float
    phase_deg: float


@dataclass
class FraFrame:
    seq: int
    points: List[FraPoint]


@dataclass
class ParamFrame:
    seq: int
    param_id: int
    words: List[int]

    def as_floats(self) -> List[float]:
        return [struct.unpack("<f", struct.pack("<I", w & 0xFFFFFFFF))[0] for w in self.words]


DebugFrame = Union[ScopeFrame, FraFrame, ParamFrame]


def crc16_ccitt(data: bytes) -> int:
    """CRC-16/CCITT-FALSE matching dpc_dbg_crc16_words()."""
    crc = 0xFFFF
    for byte in data:
        crc ^= (byte << 8)
        for _ in range(8):
            if crc & 0x8000:
                crc = ((crc << 1) ^ 0x1021) & 0xFFFF
            else:
                crc = (crc << 1) & 0xFFFF
    return crc


def _pack_words(frame_type: int, seq: int, payload_words: Sequence[int]) -> bytes:
    w1 = ((DPC_DBG_VERSION & 0xFF) << 24) | ((frame_type & 0xFF) << 16) | (seq & 0xFFFF)
    w2 = len(payload_words)
    body = struct.pack(f"<{2 + len(payload_words)}I", w1, w2, *(w & 0xFFFFFFFF for w in payload_words))
    crc = crc16_ccitt(body)
    return struct.pack("<IIII", DPC_DBG_MAGIC, w1, w2, crc) + body[8:]


def _f32_to_u32(val: float) -> int:
    return struct.unpack("<I", struct.pack("<f", float(val)))[0]


def _u32_to_f32(bits: int) -> float:
    return struct.unpack("<f", struct.pack("<I", bits & 0xFFFFFFFF))[0]


def encode_scope_frame(
    channels: Sequence[Sequence[float]],
    fs_hz: float,
    pre_trigger: int = 0,
    decimation: int = 1,
    trigger_level: float = 0.0,
    seq: int = 0,
) -> bytes:
    ch_cnt = len(channels)
    if ch_cnt < 1 or ch_cnt > 4:
        raise ValueError("channel_count must be in [1, 4]")
    depth = len(channels[0])
    if depth < 1 or depth > 0xFFFF or any(len(c) != depth for c in channels):
        raise ValueError("all channels must have equal depth in [1, 65535]")
    if pre_trigger < 0 or pre_trigger >= depth:
        raise ValueError("pre_trigger must be in [0, depth - 1]")
    if decimation < 1 or decimation > 0xFFFF:
        raise ValueError("decimation must be in [1, 65535]")
    if not math.isfinite(fs_hz) or fs_hz <= 0.0:
        raise ValueError("fs_hz must be finite and > 0")
    if not math.isfinite(trigger_level):
        raise ValueError("trigger_level must be finite")
    if seq < 0 or seq > 0xFFFF:
        raise ValueError("seq must be in [0, 65535]")
    payload = [
        (ch_cnt << 16) | depth,
        (pre_trigger << 16) | decimation,
        _f32_to_u32(fs_hz),
        _f32_to_u32(trigger_level),
    ]
    for s in range(depth):
        for c in range(ch_cnt):
            payload.append(_f32_to_u32(channels[c][s]))
    return _pack_words(DPC_DBG_TYPE_SCOPE, seq, payload)


def encode_fra_frame(points: Sequence[FraPoint], seq: int = 0) -> bytes:
    if not points:
        raise ValueError("FRA frame requires at least one point")
    if seq < 0 or seq > 0xFFFF:
        raise ValueError("seq must be in [0, 65535]")
    payload = [len(points)]
    for pt in points:
        if not (math.isfinite(pt.freq_hz) and pt.freq_hz > 0.0 and math.isfinite(pt.mag_db) and math.isfinite(pt.phase_deg)):
            raise ValueError("FRA point must have finite positive freq_hz and finite mag/phase")
        payload.extend((_f32_to_u32(pt.freq_hz), _f32_to_u32(pt.mag_db), _f32_to_u32(pt.phase_deg)))
    return _pack_words(DPC_DBG_TYPE_FRA, seq, payload)


def encode_param_frame(param_id: int, words: Sequence[int], seq: int = 0) -> bytes:
    if not words or len(words) > 0xFFFF:
        raise ValueError("PARAM frame requires [1, 65535] 32-bit words")
    if param_id < 0 or param_id > 0xFFFF:
        raise ValueError("param_id must be in [0, 65535]")
    if seq < 0 or seq > 0xFFFF:
        raise ValueError("seq must be in [0, 65535]")
    payload = [(param_id << 16) | len(words), *(w & 0xFFFFFFFF for w in words)]
    return _pack_words(DPC_DBG_TYPE_PARAM, seq, payload)


def decode_frames(blob: bytes) -> List[DebugFrame]:
    """Decode one or more concatenated DPCK debug frames with strict CRC-16 validation."""
    frames: List[DebugFrame] = []
    magic_bytes = struct.pack("<I", DPC_DBG_MAGIC)
    pos = 0
    n = len(blob)
    while pos + 16 <= n:
        idx = blob.find(magic_bytes, pos)
        if idx < 0 or idx + 16 > n:
            break
        magic, w1, payload_words, rx_crc = struct.unpack_from("<IIII", blob, idx)
        assert magic == DPC_DBG_MAGIC
        total_bytes = 16 + payload_words * 4
        if idx + total_bytes > n:
            raise ValueError(f"truncated frame at byte {idx}: need {total_bytes}, have {n - idx}")
        ver = (w1 >> 24) & 0xFF
        ftype = (w1 >> 16) & 0xFF
        seq = w1 & 0xFFFF
        if ver != DPC_DBG_VERSION:
            raise ValueError(f"unsupported protocol version {ver}")
        payload_bytes = blob[idx + 16 : idx + total_bytes]
        calc_crc = crc16_ccitt(struct.pack("<II", w1, payload_words) + payload_bytes)
        if calc_crc != (rx_crc & 0xFFFF):
            raise ValueError(f"CRC mismatch at byte {idx}: expected 0x{calc_crc:04X}, got 0x{rx_crc:04X}")
        words = struct.unpack(f"<{payload_words}I", payload_bytes)
        if ftype == DPC_DBG_TYPE_SCOPE:
            if payload_words < 4:
                raise ValueError("SCOPE payload too short")
            ch_cnt = (words[0] >> 16) & 0xFFFF
            depth = words[0] & 0xFFFF
            pre_trigger = (words[1] >> 16) & 0xFFFF
            decimation = words[1] & 0xFFFF
            fs_hz = _u32_to_f32(words[2])
            trigger_level = _u32_to_f32(words[3])
            if ch_cnt < 1 or ch_cnt > 4 or depth < 1:
                raise ValueError(f"invalid SCOPE header: ch_cnt={ch_cnt}, depth={depth}")
            if pre_trigger >= depth or decimation < 1:
                raise ValueError(f"invalid SCOPE timing: pre_trigger={pre_trigger}, decimation={decimation}")
            if not math.isfinite(fs_hz) or fs_hz <= 0.0 or not math.isfinite(trigger_level):
                raise ValueError(f"invalid SCOPE sampling metadata: fs_hz={fs_hz}, trigger={trigger_level}")
            expected = 4 + ch_cnt * depth
            if payload_words != expected:
                raise ValueError(f"SCOPE payload length mismatch: {payload_words} != {expected}")
            ch_data = [[0.0] * depth for _ in range(ch_cnt)]
            k = 4
            for s in range(depth):
                for c in range(ch_cnt):
                    ch_data[c][s] = _u32_to_f32(words[k])
                    k += 1
            frames.append(ScopeFrame(seq, ch_cnt, depth, pre_trigger, decimation, fs_hz, trigger_level, ch_data))
        elif ftype == DPC_DBG_TYPE_FRA:
            if payload_words < 1:
                raise ValueError("FRA payload too short")
            cnt = words[0]
            if payload_words != 1 + 3 * cnt:
                raise ValueError(f"FRA payload length mismatch: {payload_words} != {1 + 3 * cnt}")
            pts = [
                FraPoint(_u32_to_f32(words[1 + 3 * i]), _u32_to_f32(words[2 + 3 * i]), _u32_to_f32(words[3 + 3 * i]))
                for i in range(cnt)
            ]
            frames.append(FraFrame(seq, pts))
        elif ftype == DPC_DBG_TYPE_PARAM:
            if payload_words < 1:
                raise ValueError("PARAM payload too short")
            param_id = (words[0] >> 16) & 0xFFFF
            wcnt = words[0] & 0xFFFF
            if payload_words != 1 + wcnt:
                raise ValueError(f"PARAM payload length mismatch: {payload_words} != {1 + wcnt}")
            frames.append(ParamFrame(seq, param_id, list(words[1:])))
        else:
            raise ValueError(f"unknown frame type {ftype}")
        pos = idx + total_bytes
    return frames
