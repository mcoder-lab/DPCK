# SPDX-License-Identifier: Apache-2.0
"""Offline digital power & motor control compensator synthesis tools for DPCK."""

from .compensator import (
    design_notch,
    design_pi_rl,
    design_pr,
    design_type2_2p2z,
    design_type3_3p3z,
    eval_discrete_frf,
    format_c_struct,
)

__all__ = [
    "design_pi_rl",
    "design_type2_2p2z",
    "design_type3_3p3z",
    "design_pr",
    "design_notch",
    "eval_discrete_frf",
    "format_c_struct",
]
