/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_ato_f32.c。 */
/** @file dpc_ato_f64.c
 *  @brief 角度跟踪观测器参数检查。
 */
#include "L2/ctrl/observer/dpc_ato_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_ato_init_f64(dpc_ato_f64_t *ato, const dpc_ato_cfg_f64_t *cfg)
{
    if (ato == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_ato_f64_t empty = {0};
    *ato                             = empty;
    if ((cfg == NULL) || !dpc_isfinite_f64(cfg->ts) || !dpc_isfinite_f64(cfg->kp) || !dpc_isfinite_f64(cfg->ki) ||
        !dpc_isfinite_f64(cfg->speed_limit))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->ts < 1.0e-6) || (cfg->ts > 1.0e-3) || (cfg->kp < 0.0) || (cfg->kp > 1.0e5) || (cfg->ki < 0.0) ||
        (cfg->ki > 1.0e6) || (cfg->speed_limit <= 0.0) || (cfg->speed_limit > 1000.0))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_pi_cfg_f64_t pi     = {cfg->kp, cfg->ki, cfg->ts, -cfg->speed_limit, cfg->speed_limit};
    const dpc_status_t     status = dpc_pi_init_f64(&ato->loop, &pi);
    if (status == DPC_OK)
    {
        ato->ts = cfg->ts;
    }
    return status;
}

dpc_status_t dpc_ato_reset_f64(dpc_ato_f64_t *ato, dpc_f64_t theta)
{
    if ((ato == NULL) || (ato->ts <= 0.0))
    {
        return DPC_ERR_STATE;
    }
    if ((dpc_isfinite_f64(theta) == 0u) ||
        (theta < 0.0) || (theta >= DPC_M_TWO_PI_F64))
    {
        return DPC_ERR_RANGE;
    }
    dpc_pi_reset_f64(&ato->loop, 0.0);
    ato->omega = 0.0;
    ato->theta = theta;
    return DPC_OK;
}
dpc_status_t dpc_ato_run_checked_f64(dpc_ato_f64_t *ato,
                                      dpc_f64_t measured, dpc_f64_t *theta)
{
    if (theta == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *theta = 0.0;
    if ((ato == NULL) || (ato->ts <= 0.0))
    {
        return DPC_ERR_STATE;
    }
    if ((dpc_isfinite_f64(measured) == 0u) ||
        (measured < 0.0) || (measured >= DPC_M_TWO_PI_F64))
    {
        (void)dpc_ato_reset_f64(ato, 0.0);
        return DPC_ERR_RANGE;
    }
    *theta = dpc_ato_run_f64(ato, measured);
    return DPC_OK;
}
