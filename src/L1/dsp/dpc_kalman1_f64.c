/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_kalman1_f32.c。 */
/** @file dpc_kalman1_f64.c
 *  @brief 标量过程更新、测量增益与受限误差协方差。
 */
#include "L1/dsp/dpc_kalman1_f64.h"
#include "L0/core/dpc_finite.h"
#include "L0/core/dpc_numeric.h"
#include <stddef.h>

dpc_status_t dpc_kalman1_init_f64(dpc_kalman1_f64_t *kalman, dpc_f64_t initial,
                                   dpc_f64_t variance, dpc_f64_t q, dpc_f64_t r)
{
    if (kalman == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_kalman1_f64_t empty = {0};
    *kalman = empty;
    if ((dpc_isfinite_f64(initial) == 0u) || (dpc_isfinite_f64(variance) == 0u) ||
        (dpc_isfinite_f64(q) == 0u) || (dpc_isfinite_f64(r) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((initial < -1.0e6) || (initial > 1.0e6) ||
        (variance < 0.0) || (variance > 1.0e8) || (q < 0.0) ||
        (q > 1.0e8) || (r <= 0.0) || (r > 1.0e8))
    {
        return DPC_ERR_RANGE;
    }
    kalman->estimate = initial;
    kalman->variance = variance;
    kalman->q = q;
    kalman->r = r;
    return DPC_OK;
}

dpc_status_t dpc_kalman1_run_f64(dpc_kalman1_f64_t *kalman, dpc_f64_t measurement,
                                  dpc_f64_t *estimate)
{
    if (estimate == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *estimate = 0.0;
    if ((kalman == NULL) || (kalman->r <= 0.0))
    {
        return DPC_ERR_PARAM;
    }
    if ((dpc_isfinite_f64(measurement) == 0u) ||
        (measurement < -1.0e6) || (measurement > 1.0e6))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_f64_t prior = kalman->variance + kalman->q;
    const dpc_f64_t gain = prior / (prior + kalman->r);
    kalman->estimate += gain * (measurement - kalman->estimate);
    kalman->variance = dpc_flush_tiny_f64((1.0 - gain) * prior);
    *estimate = kalman->estimate;
    return DPC_OK;
}
