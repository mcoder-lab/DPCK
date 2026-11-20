/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_ntc_f32.c
 *  @brief 温度随 NTC 高侧分压反向变化，五节点单调分段插值。
 */
#include "L2/pe/measure/dpc_ntc_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_ntc_init_f32(dpc_ntc_f32_t *ntc, const dpc_ntc_cfg_f32_t *cfg)
{
    if (ntc == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_ntc_f32_t empty = {0};
    *ntc = empty;
    if (cfg == NULL)
    {
        return DPC_ERR_PARAM;
    }
    for (uint16_t i = 0u; i < DPC_NTC_POINTS; ++i)
    {
        if ((dpc_isfinite_f32(cfg->ratio[i]) == 0u) ||
            (dpc_isfinite_f32(cfg->temp_c[i]) == 0u))
        {
            return DPC_ERR_PARAM;
        }
        if ((cfg->ratio[i] <= 0.0f) || (cfg->ratio[i] >= 1.0f) ||
            (cfg->temp_c[i] < -100.0f) || (cfg->temp_c[i] > 250.0f))
        {
            return DPC_ERR_RANGE;
        }
        if ((i > 0u) && ((cfg->ratio[i] - cfg->ratio[i-1u] < 1.0e-6f) ||
            (cfg->temp_c[i] >= cfg->temp_c[i-1u])))
        {
            return DPC_ERR_RANGE;
        }
    }
    dpc_ntc_f32_t next = {0};
    next.cfg = *cfg;
    for (uint16_t i = 0u; i < DPC_NTC_POINTS-1u; ++i)
    {
        next.inv_span[i] = 1.0f / (cfg->ratio[i+1u] - cfg->ratio[i]);
    }
    *ntc = next;
    return DPC_OK;
}

dpc_status_t dpc_ntc_run_f32(const dpc_ntc_f32_t *ntc, dpc_f32_t ratio, dpc_f32_t *temp_c)
{
    if (temp_c == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *temp_c = 0.0f;
    if (ntc == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((dpc_isfinite_f32(ratio) == 0u) ||
        (ratio < ntc->cfg.ratio[0]) || (ratio > ntc->cfg.ratio[DPC_NTC_POINTS-1u]))
    {
        return DPC_ERR_RANGE;
    }
    for (uint16_t i = 0u; i < DPC_NTC_POINTS-1u; ++i)
    {
        if (ratio <= ntc->cfg.ratio[i+1u])
        {
            const dpc_f32_t f = (ratio - ntc->cfg.ratio[i]) * ntc->inv_span[i];
            *temp_c = ntc->cfg.temp_c[i] +
                      f * (ntc->cfg.temp_c[i+1u] - ntc->cfg.temp_c[i]);
            return DPC_OK;
        }
    }
    return DPC_ERR_STATE;
}
