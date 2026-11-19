# SPDX-License-Identifier: Apache-2.0
"""PI reference using Python binary64 arithmetic and explicit sample state."""

from dataclasses import dataclass


@dataclass(frozen=True)
class Config:
    kp: float
    ki: float
    ts: float
    lower: float
    upper: float


def samples(config, errors, initial=0.0):
    integral = initial
    for error in errors:
        increment = config.ki * config.ts * error
        trial = integral + increment
        raw = config.kp * error + trial
        output = max(config.lower, min(config.upper, raw))
        saturated = output != raw
        # 从积分增量的方向判定饱和是否加深，独立于 C 实现所用的误差符号。
        deepens = (raw > config.upper and increment > 0.0) or (
            raw < config.lower and increment < 0.0
        )
        if not deepens:
            integral = max(min(0.0, config.lower), min(max(0.0, config.upper), trial))
        yield (output, integral, int(saturated))
