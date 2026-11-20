/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_ddsrf_pll_f32.c。 */
/** @file dpc_ddsrf_pll_f64.c
 *  @brief 双 SRF 正负序 2θ 解耦的离散低通实现。
 */
#include "L2/ctrl/observer/dpc_ddsrf_pll_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>
dpc_status_t dpc_ddsrf_pll_init_f64(dpc_ddsrf_pll_f64_t *pll,
                                     const dpc_ddsrf_pll_cfg_f64_t *cfg)
{
    if (pll == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_ddsrf_pll_f64_t empty = {0};
    *pll = empty;
    if ((cfg == NULL) || (dpc_isfinite_f64(cfg->tau) == 0u) ||
        (dpc_isfinite_f64(cfg->min_amplitude) == 0u) ||
        (dpc_isfinite_f64(cfg->q_tolerance) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->tau < cfg->srf.ts) || (cfg->tau > 1.0) ||
        (cfg->min_amplitude <= 0.0) || (cfg->min_amplitude >= 1.0) ||
        (cfg->q_tolerance <= 0.0) || (cfg->q_tolerance >= 1.0) ||
        (cfg->confirm_ticks < 4u) || (cfg->confirm_ticks > 10000u))
    {
        return DPC_ERR_RANGE;
    }
    if (dpc_srf_pll_init_f64(&pll->pll, &cfg->srf) != DPC_OK)
    {
        *pll = empty;
        return DPC_ERR_RANGE;
    }
    pll->alpha = cfg->srf.ts/(cfg->srf.ts+cfg->tau);
    pll->min_d = cfg->min_amplitude;
    pll->q_tolerance = cfg->q_tolerance;
    pll->confirm_ticks = cfg->confirm_ticks;
    pll->ready = 1u;
    return DPC_OK;
}
dpc_status_t dpc_ddsrf_pll_run_f64(dpc_ddsrf_pll_f64_t *pll, const dpc_ab_f64_t *ab)
{
    if ((pll == NULL) || (pll->ready == 0u))
    {
        return DPC_ERR_STATE;
    }
    if ((ab == NULL) || (dpc_isfinite_f64(ab->alpha) == 0u) ||
        (dpc_isfinite_f64(ab->beta) == 0u) ||
        (ab->alpha < -2.0) || (ab->alpha > 2.0) ||
        (ab->beta < -2.0) || (ab->beta > 2.0))
    {
        dpc_ddsrf_pll_reset_f64(pll);
        return DPC_ERR_RANGE;
    }
    dpc_sincos_f64_t trig;
    const dpc_f64_t theta = pll->pll.theta;
    dpc_trig_sincos_f64(theta, &trig);
    dpc_f64_t doubled = theta+theta;
    if (doubled >= DPC_M_TWO_PI_F64)
    {
        doubled -= DPC_M_TWO_PI_F64;
    }
    dpc_sincos_f64_t twotheta;
    dpc_trig_sincos_f64(doubled, &twotheta);
    const dpc_f64_t dpos = ab->alpha*trig.cos + ab->beta*trig.sin;
    const dpc_f64_t qpos = ab->beta*trig.cos - ab->alpha*trig.sin;
    const dpc_f64_t dneg = ab->alpha*trig.cos - ab->beta*trig.sin;
    const dpc_f64_t qneg = ab->alpha*trig.sin + ab->beta*trig.cos;
    /* 正/负旋转坐标系的交叉分量方向相反，2θ 补偿必须保留正确符号。 */
    const dpc_f64_t pd = dpos - (pll->neg.d*twotheta.cos + pll->neg.q*twotheta.sin);
    const dpc_f64_t pq = qpos - (-pll->neg.d*twotheta.sin + pll->neg.q*twotheta.cos);
    const dpc_f64_t nd = dneg - (pll->pos.d*twotheta.cos - pll->pos.q*twotheta.sin);
    const dpc_f64_t nq = qneg - (pll->pos.d*twotheta.sin + pll->pos.q*twotheta.cos);
    pll->pos.d += pll->alpha*(pd-pll->pos.d);
    pll->pos.q += pll->alpha*(pq-pll->pos.q);
    pll->neg.d += pll->alpha*(nd-pll->neg.d);
    pll->neg.q += pll->alpha*(nq-pll->neg.q);
    pll->pll.d_axis = pll->pos.d;
    pll->pll.q_error = pll->pos.q;
    pll->pll.omega = pll->pll.omega_nom+dpc_pi_run_f64(&pll->pll.loop, pll->pos.q);
    pll->pll.theta += pll->pll.omega*pll->pll.ts;
    if (pll->pll.theta >= DPC_M_TWO_PI_F64)
    {
        pll->pll.theta -= DPC_M_TWO_PI_F64;
    }
    if ((pll->pos.d >= pll->min_d) &&
        (pll->pos.q < pll->q_tolerance) && (pll->pos.q > -pll->q_tolerance))
    {
        if (pll->stable < pll->confirm_ticks)
        {
            ++pll->stable;
        }
        if (pll->stable >= pll->confirm_ticks)
        {
            pll->valid = 1u;
        }
    }
    else
    {
        pll->stable = 0u;
        pll->valid = 0u;
    }
    return DPC_OK;
}
void dpc_ddsrf_pll_reset_f64(dpc_ddsrf_pll_f64_t *pll)
{
    dpc_pi_reset_f64(&pll->pll.loop, 0.0);
    pll->pll.theta = 0.0;
    pll->pll.omega = pll->pll.omega_nom;
    pll->pll.q_error = 0.0;
    pll->pll.d_axis = 0.0;
    pll->pos.d = 0.0;
    pll->pos.q = 0.0;
    pll->neg.d = 0.0;
    pll->neg.q = 0.0;
    pll->stable = 0u;
    pll->valid = 0u;
}
