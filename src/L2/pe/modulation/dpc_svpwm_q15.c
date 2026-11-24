/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_svpwm_q15.c
 *  @brief Q15 定点极值零序注入 SVPWM 实现。
 */
#include "L2/pe/modulation/dpc_svpwm_q15.h"

dpc_status_t dpc_svpwm_step_q15(const dpc_ab_q15_t *ab, dpc_svpwm_out_q15_t *out)
{
    if ((ab == NULL) || (out == NULL))
    {
        return DPC_ERR_PARAM;
    }

    const int32_t half      = (int32_t)16384;
    const int32_t scale     = (int32_t)32768L;
    const int32_t va        = (int32_t)ab->alpha;
    const int32_t half_a    = va / (int32_t)2;
    const int32_t sqrt3_b_p = (int32_t)ab->beta * (int32_t)DPC_Q15_SQRT3_2;
    const int32_t sqrt3_b   = (sqrt3_b_p >= 0) ? ((sqrt3_b_p + half) / scale) : -((-sqrt3_b_p + half) / scale);
    const int32_t vb        = -half_a + sqrt3_b;
    const int32_t vc        = -half_a - sqrt3_b;

    int32_t vmax = va;
    int32_t vmin = va;
    if (vb > vmax)
    {
        vmax = vb;
    }
    if (vc > vmax)
    {
        vmax = vc;
    }
    if (vb < vmin)
    {
        vmin = vb;
    }
    if (vc < vmin)
    {
        vmin = vc;
    }

    const int32_t vzero = (vmax + vmin) / (int32_t)2;
    int32_t       da    = (int32_t)DPC_Q15_ONE_HALF + (va - vzero);
    int32_t       db    = (int32_t)DPC_Q15_ONE_HALF + (vb - vzero);
    int32_t       dc    = (int32_t)DPC_Q15_ONE_HALF + (vc - vzero);

    uint16_t saturated = 0u;
    if ((da < 0) || (da > (int32_t)DPC_Q15_MAX) || (db < 0) || (db > (int32_t)DPC_Q15_MAX) || (dc < 0) ||
        (dc > (int32_t)DPC_Q15_MAX))
    {
        saturated = 1u;
    }

    if (da < 0)
    {
        da = 0;
    }
    else if (da > (int32_t)DPC_Q15_MAX)
    {
        da = (int32_t)DPC_Q15_MAX;
    }
    if (db < 0)
    {
        db = 0;
    }
    else if (db > (int32_t)DPC_Q15_MAX)
    {
        db = (int32_t)DPC_Q15_MAX;
    }
    if (dc < 0)
    {
        dc = 0;
    }
    else if (dc > (int32_t)DPC_Q15_MAX)
    {
        dc = (int32_t)DPC_Q15_MAX;
    }

    out->da        = (dpc_q15_t)da;
    out->db        = (dpc_q15_t)db;
    out->dc        = (dpc_q15_t)dc;
    out->saturated = saturated;
    return DPC_OK;
}
