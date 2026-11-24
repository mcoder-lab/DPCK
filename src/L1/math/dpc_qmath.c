/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_qmath.c
 *  @brief Q15/Q31 标幺转换与四分之一波正余弦查表线性插值实现。
 */
#include "L1/math/dpc_qmath.h"
#include "L0/core/dpc_finite.h"

/* 65 点四分之一波正弦表：round(32767 * sin(i * π / 128)), i = 0..64。 */
static const dpc_q15_t dpc_q15_sin_qtr_lut[65] = {
    0,     804,   1608,  2410,  3212,  4011,  4808,  5602,  6393,  7179,  7962,  8739,  9512,
    10278, 11039, 11793, 12539, 13279, 14010, 14732, 15446, 16151, 16846, 17530, 18204, 18868,
    19519, 20159, 20787, 21403, 22005, 22594, 23170, 23731, 24279, 24811, 25329, 25832, 26319,
    26790, 27245, 27683, 28105, 28510, 28898, 29268, 29621, 29956, 30273, 30571, 30852, 31113,
    31356, 31580, 31785, 31971, 32137, 32285, 32412, 32521, 32609, 32678, 32728, 32757, 32767,
};

static dpc_q15_t dpc_priv_sin_lookup_q15(uint16_t angle_u16)
{
    const uint16_t quadrant = (uint16_t)(angle_u16 >> 14);
    uint16_t       phase    = (uint16_t)(angle_u16 & 0x3FFFu);
    if ((quadrant == 1u) || (quadrant == 3u))
    {
        phase = (uint16_t)(0x4000u - phase);
    }
    const uint16_t index = (uint16_t)(phase >> 8);
    const uint16_t frac  = (uint16_t)(phase & 0x00FFu);
    int32_t        val;
    if (index >= 64u)
    {
        val = (int32_t)dpc_q15_sin_qtr_lut[64];
    }
    else
    {
        const int32_t y0   = (int32_t)dpc_q15_sin_qtr_lut[index];
        const int32_t y1   = (int32_t)dpc_q15_sin_qtr_lut[index + 1u];
        const int32_t diff = y1 - y0;
        val                = y0 + ((diff * (int32_t)frac + (int32_t)128) / (int32_t)256);
    }
    if (quadrant >= 2u)
    {
        val = -val;
    }
    return dpc_sat_q15(val);
}

dpc_q15_t dpc_f32_to_q15(dpc_f32_t value)
{
    if (dpc_isfinite_f32(value) == 0u)
    {
        return 0;
    }
    if (value >= 0.99996948f)
    {
        return DPC_Q15_MAX;
    }
    if (value <= -1.0f)
    {
        return DPC_Q15_MIN;
    }
    const dpc_f32_t scaled = value * 32768.0f;
    const int32_t   rounded =
        (scaled >= 0.0f) ? (int32_t)(scaled + 0.5f) : (int32_t)(scaled - 0.5f);
    return dpc_sat_q15(rounded);
}

dpc_q31_t dpc_f32_to_q31(dpc_f32_t value)
{
    if (dpc_isfinite_f32(value) == 0u)
    {
        return 0;
    }
    if (value >= 0.99999994f)
    {
        return DPC_Q31_MAX;
    }
    if (value <= -1.0f)
    {
        return DPC_Q31_MIN;
    }
    const dpc_f32_t scaled = value * 2147483648.0f;
    return dpc_sat_q31((int64_t)scaled);
}

void dpc_trig_sincos_q15(uint16_t angle_u16, dpc_sincos_q15_t *out)
{
    DPC_ASSERT(out != NULL);
    out->sin = dpc_priv_sin_lookup_q15(angle_u16);
    out->cos = dpc_priv_sin_lookup_q15((uint16_t)(angle_u16 + 0x4000u));
}
