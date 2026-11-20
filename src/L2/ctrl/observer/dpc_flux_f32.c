/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_flux_f32.c
 *  @brief q 轴电压方程磁链观测并限制低速无可观测区。
 */
#include "L2/ctrl/observer/dpc_flux_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_flux_init_f32(dpc_flux_f32_t *obs, const dpc_flux_cfg_f32_t *cfg)
{
    if (obs == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_flux_f32_t empty = {0};
    *obs                              = empty;
    if ((cfg == NULL) || !dpc_isfinite_f32(cfg->ts) || !dpc_isfinite_f32(cfg->rs) || !dpc_isfinite_f32(cfg->ld) ||
        !dpc_isfinite_f32(cfg->lq) || !dpc_isfinite_f32(cfg->tau) || !dpc_isfinite_f32(cfg->omega_min) ||
        !dpc_isfinite_f32(cfg->flux_max))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->ts < 1.0e-6f) || (cfg->ts > 0.01f) || (cfg->rs <= 0.0f) || (cfg->rs > 100.0f) || (cfg->ld <= 0.0f) ||
        (cfg->ld > 1.0f) || (cfg->lq <= 0.0f) || (cfg->lq > 1.0f) || (cfg->tau < cfg->ts) || (cfg->tau > 100.0f) ||
        (cfg->omega_min < 1.0f) || (cfg->omega_min > 1.0e4f) || (cfg->flux_max <= 0.0f) || (cfg->flux_max > 10.0f))
    {
        return DPC_ERR_RANGE;
    }
    obs->rs        = cfg->rs;
    obs->ld        = cfg->ld;
    obs->lq        = cfg->lq;
    obs->inv_ts    = 1.0f / cfg->ts;
    obs->alpha     = cfg->ts / (cfg->tau + cfg->ts);
    obs->omega_min = cfg->omega_min;
    obs->flux_max  = cfg->flux_max;
    obs->ready     = 1u;
    return DPC_OK;
}

dpc_status_t dpc_flux_run_f32(dpc_flux_f32_t *obs, dpc_f32_t vq, dpc_f32_t id, dpc_f32_t iq, dpc_f32_t omega)
{
    if ((obs == NULL) || (obs->ready == 0u))
    {
        return DPC_ERR_STATE;
    }
    if (!dpc_isfinite_f32(vq) || !dpc_isfinite_f32(id) || !dpc_isfinite_f32(iq) || !dpc_isfinite_f32(omega) ||
        (vq < -1000.0f) || (vq > 1000.0f) || (id < -100.0f) || (id > 100.0f) || (iq < -100.0f) || (iq > 100.0f) ||
        (omega < -1.0e4f) || (omega > 1.0e4f))
    {
        obs->valid  = 0u;
        obs->primed = 0u;
        return DPC_ERR_PARAM;
    }
    const dpc_f32_t previous = obs->prev_iq;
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
    const dpc_f32_t derivative = (iq - previous) * obs->inv_ts;
    const dpc_f32_t emf        = vq - obs->rs * iq - obs->lq * derivative - omega * obs->ld * id;
    const dpc_f32_t estimated  = emf / omega;
    if (!dpc_isfinite_f32(estimated) || (estimated < 0.0f) || (estimated > obs->flux_max))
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

void dpc_flux_reset_f32(dpc_flux_f32_t *obs)
{
    obs->prev_iq = 0.0f;
    obs->flux = 0.0f;
    obs->primed = 0u;
    obs->valid = 0u;
}
