/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_kalman1_f32.c
 *  @brief 标量过程更新、测量增益与受限误差协方差。
 */
#include "L1/dsp/dpc_kalman1_f32.h"
#include "L0/core/dpc_finite.h"
#include "L0/core/dpc_numeric.h"
#include <stddef.h>

dpc_status_t dpc_kalman1_init_f32(dpc_kalman1_f32_t *kalman, dpc_f32_t initial,
                                   dpc_f32_t variance, dpc_f32_t q, dpc_f32_t r)
{
    if (kalman == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_kalman1_f32_t empty = {0};
    *kalman = empty;
    if ((dpc_isfinite_f32(initial) == 0u) || (dpc_isfinite_f32(variance) == 0u) ||
        (dpc_isfinite_f32(q) == 0u) || (dpc_isfinite_f32(r) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((initial < -1.0e6f) || (initial > 1.0e6f) ||
        (variance < 0.0f) || (variance > 1.0e8f) || (q < 0.0f) ||
        (q > 1.0e8f) || (r <= 0.0f) || (r > 1.0e8f))
    {
        return DPC_ERR_RANGE;
    }
    kalman->estimate = initial;
    kalman->variance = variance;
    kalman->q = q;
    kalman->r = r;
    return DPC_OK;
}

dpc_status_t dpc_kalman1_run_f32(dpc_kalman1_f32_t *kalman, dpc_f32_t measurement,
                                  dpc_f32_t *estimate)
{
    if (estimate == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *estimate = 0.0f;
    if ((kalman == NULL) || (kalman->r <= 0.0f))
    {
        return DPC_ERR_PARAM;
    }
    if ((dpc_isfinite_f32(measurement) == 0u) ||
        (measurement < -1.0e6f) || (measurement > 1.0e6f))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_f32_t prior = kalman->variance + kalman->q;
    const dpc_f32_t gain = prior / (prior + kalman->r);
    kalman->estimate += gain * (measurement - kalman->estimate);
    kalman->variance = dpc_flush_tiny_f32((1.0f - gain) * prior);
    *estimate = kalman->estimate;
    return DPC_OK;
}
