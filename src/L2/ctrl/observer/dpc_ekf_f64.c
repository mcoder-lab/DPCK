/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_ekf_f32.c。 */
/** @file dpc_ekf_f64.c
 *  @brief 常速预测、周期角创新、二状态协方差更新。
 */
#include "L2/ctrl/observer/dpc_ekf_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>
dpc_status_t dpc_ekf_init_f64(dpc_ekf_f64_t *ekf, const dpc_ekf_cfg_f64_t *cfg)
{
    if (ekf == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_ekf_f64_t empty = {0};
    *ekf = empty;
    if ((cfg == NULL) || (dpc_isfinite_f64(cfg->ts) == 0u) ||
        (dpc_isfinite_f64(cfg->q_theta) == 0u) ||
        (dpc_isfinite_f64(cfg->q_omega) == 0u) ||
        (dpc_isfinite_f64(cfg->r_theta) == 0u) ||
        (dpc_isfinite_f64(cfg->speed_max) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->ts < 1.0e-6) || (cfg->ts > 0.01) ||
        (cfg->q_theta < 1.0e-8) || (cfg->q_theta > 1.0) ||
        (cfg->q_omega < 1.0e-8) || (cfg->q_omega > 1.0e3) ||
        (cfg->r_theta < 1.0e-8) || (cfg->r_theta > 1.0) ||
        (cfg->speed_max <= 0.0) || (cfg->speed_max > 1000.0))
    {
        return DPC_ERR_RANGE;
    }
    ekf->cfg = *cfg;
    ekf->p11 = cfg->r_theta;
    ekf->p22 = cfg->q_omega;
    ekf->ready = 1u;
    return DPC_OK;
}
dpc_status_t dpc_ekf_reset_f64(dpc_ekf_f64_t *ekf, dpc_f64_t theta, dpc_f64_t omega)
{
    if ((ekf == NULL) || (ekf->ready == 0u))
    {
        return DPC_ERR_STATE;
    }
    if ((dpc_isfinite_f64(theta) == 0u) || (dpc_isfinite_f64(omega) == 0u) ||
        (theta < 0.0) || (theta >= DPC_M_TWO_PI_F64) ||
        (omega < -ekf->cfg.speed_max) || (omega > ekf->cfg.speed_max))
    {
        ekf->valid = 0u;
        return DPC_ERR_RANGE;
    }
    ekf->theta = theta;
    ekf->omega = omega;
    ekf->p11 = ekf->cfg.r_theta;
    ekf->p12 = 0.0;
    ekf->p22 = ekf->cfg.q_omega;
    ekf->valid = 0u;
    return DPC_OK;
}
dpc_status_t dpc_ekf_run_f64(dpc_ekf_f64_t *ekf, dpc_f64_t measured)
{
    if ((ekf == NULL) || (ekf->ready == 0u))
    {
        return DPC_ERR_STATE;
    }
    if ((dpc_isfinite_f64(measured) == 0u) ||
        (measured < 0.0) || (measured >= DPC_M_TWO_PI_F64))
    {
        ekf->valid = 0u;
        return DPC_ERR_RANGE;
    }
    const dpc_f64_t ts = ekf->cfg.ts;
    dpc_f64_t predicted = ekf->theta + ts*ekf->omega;
    predicted = dpc_angle_wrap_0_2pi_f64(predicted);
    const dpc_f64_t p11 = ekf->p11 + 2.0*ts*ekf->p12 +
                          ts*ts*ekf->p22 + ekf->cfg.q_theta;
    const dpc_f64_t p12 = ekf->p12 + ts*ekf->p22;
    const dpc_f64_t p22 = ekf->p22 + ekf->cfg.q_omega;
    const dpc_f64_t innovation = dpc_angle_diff_f64(measured,predicted);
    const dpc_f64_t denom = p11 + ekf->cfg.r_theta;
    if ((dpc_isfinite_f64(denom) == 0u) || (denom <= 0.0))
    {
        ekf->valid = 0u;
        return DPC_ERR_NUMERIC;
    }
    const dpc_f64_t k1 = p11/denom;
    const dpc_f64_t k2 = p12/denom;
    ekf->theta = dpc_angle_wrap_0_2pi_f64(predicted + k1*innovation);
    ekf->omega += k2*innovation;
    if (ekf->omega > ekf->cfg.speed_max)
    {
        ekf->omega = ekf->cfg.speed_max;
    }
    else if (ekf->omega < -ekf->cfg.speed_max)
    {
        ekf->omega = -ekf->cfg.speed_max;
    }
    /* Joseph 形式的标量 H=[1,0] 化简，避免对称性漂移。 */
    ekf->p11 = (1.0-k1)*p11;
    ekf->p12 = (1.0-k1)*p12;
    ekf->p22 = p22-k2*p12;
    if ((ekf->p11 < 0.0) || (ekf->p22 < 0.0) ||
        (dpc_isfinite_f64(ekf->p11) == 0u) || (dpc_isfinite_f64(ekf->p22) == 0u))
    {
        ekf->valid = 0u;
        return DPC_ERR_NUMERIC;
    }
    ekf->valid = 1u;
    return DPC_OK;
}
