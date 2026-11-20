/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_flux_f32.c。 */
/** @file dpc_flux_f64.c
 *  @brief q 轴电压方程磁链观测并限制低速无可观测区。
 */
#include "L2/ctrl/observer/dpc_flux_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_flux_init_f64(dpc_flux_f64_t *obs, const dpc_flux_cfg_f64_t *cfg)
{
    if (obs == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_flux_f64_t empty = {0};
    *obs                              = empty;
    if ((cfg == NULL) || !dpc_isfinite_f64(cfg->ts) || !dpc_isfinite_f64(cfg->rs) || !dpc_isfinite_f64(cfg->ld) ||
        !dpc_isfinite_f64(cfg->lq) || !dpc_isfinite_f64(cfg->tau) || !dpc_isfinite_f64(cfg->omega_min) ||
        !dpc_isfinite_f64(cfg->flux_max))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->ts < 1.0e-6) || (cfg->ts > 0.01) || (cfg->rs <= 0.0) || (cfg->rs > 100.0) || (cfg->ld <= 0.0) ||
        (cfg->ld > 1.0) || (cfg->lq <= 0.0) || (cfg->lq > 1.0) || (cfg->tau < cfg->ts) || (cfg->tau > 100.0) ||
        (cfg->omega_min < 1.0) || (cfg->omega_min > 1.0e4) || (cfg->flux_max <= 0.0) || (cfg->flux_max > 10.0))
    {
        return DPC_ERR_RANGE;
    }
    obs->rs        = cfg->rs;
    obs->ld        = cfg->ld;
    obs->lq        = cfg->lq;
    obs->inv_ts    = 1.0 / cfg->ts;
    obs->alpha     = cfg->ts / (cfg->tau + cfg->ts);
    obs->omega_min = cfg->omega_min;
    obs->flux_max  = cfg->flux_max;
    obs->ready     = 1u;
    return DPC_OK;
}

dpc_status_t dpc_flux_run_f64(dpc_flux_f64_t *obs, dpc_f64_t vq, dpc_f64_t id, dpc_f64_t iq, dpc_f64_t omega)
{
    if ((obs == NULL) || (obs->ready == 0u))
    {
        return DPC_ERR_STATE;
    }
    if (!dpc_isfinite_f64(vq) || !dpc_isfinite_f64(id) || !dpc_isfinite_f64(iq) || !dpc_isfinite_f64(omega) ||
        (vq < -1000.0) || (vq > 1000.0) || (id < -100.0) || (id > 100.0) || (iq < -100.0) || (iq > 100.0) ||
        (omega < -1.0e4) || (omega > 1.0e4))
    {
        obs->valid  = 0u;
        obs->primed = 0u;
        return DPC_ERR_PARAM;
    }
    const dpc_f64_t previous = obs->prev_iq;
    obs->prev_iq             = iq;
    if (obs->primed == 0u)
    {
        obs->primed = 1u;
        obs->valid  = 0u;
        return DPC_ERR_STATE;
    }
    if ((omega < obs->omega_min) && (omega > -obs->omega_min))
    {
        obs->valid = 0u;
        return DPC_ERR_STATE;
    }
    /* vq=Rs iq + Lq diq/dt + omega_e (Ld id + psi_f)。 */
    const dpc_f64_t derivative = (iq - previous) * obs->inv_ts;
    const dpc_f64_t emf        = vq - obs->rs * iq - obs->lq * derivative - omega * obs->ld * id;
    const dpc_f64_t estimated  = emf / omega;
    if (!dpc_isfinite_f64(estimated) || (estimated < 0.0) || (estimated > obs->flux_max))
    {
        obs->valid = 0u;
        return DPC_ERR_NUMERIC;
    }
    if (obs->valid == 0u)
    {
        obs->flux = estimated;
    }
    else
    {
        obs->flux += obs->alpha * (estimated - obs->flux);
    }
    obs->valid = 1u;
    return DPC_OK;
}

void dpc_flux_reset_f64(dpc_flux_f64_t *obs)
{
    obs->prev_iq = 0.0;
    obs->flux = 0.0;
    obs->primed = 0u;
    obs->valid = 0u;
}
