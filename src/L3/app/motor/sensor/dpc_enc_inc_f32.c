/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_enc_inc_f32.c
 *  @brief 计数器回绕下的增量编码器电角度和机械测速。
 */
#include "L3/app/motor/sensor/dpc_enc_inc_f32.h"
#include "L0/core/dpc_finite.h"
#include "L1/math/dpc_angle_f32.h"
#include <stddef.h>

dpc_status_t dpc_enc_inc_init_f32(dpc_enc_inc_f32_t *enc, const dpc_enc_inc_cfg_f32_t *cfg,
                                  dpc_f32_t ts_speed)
{
    if (enc == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_enc_inc_f32_t empty = {0};
    *enc                          = empty;
    if ((cfg == NULL) || !dpc_isfinite_f32(ts_speed))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->counts_per_rev < 2u) || (cfg->counts_per_rev > 1048576u) ||
        (cfg->zero >= cfg->counts_per_rev) || (cfg->pole_pairs == 0u) || (cfg->pole_pairs > 128u) ||
        ((cfg->direction != 1) && (cfg->direction != -1)) || (ts_speed < 1.0e-6f) ||
        (ts_speed > 1.0f))
    {
        return DPC_ERR_RANGE;
    }
    enc->cfg = *cfg;
    /* 经上界检查，计数能由 f32 精确表示。 */
    enc->rev_per_count = 1.0f / (dpc_f32_t)cfg->counts_per_rev;
    enc->speed_factor  = (DPC_M_TWO_PI_F32 * enc->rev_per_count) / ts_speed;
    return DPC_OK;
}

dpc_f32_t dpc_enc_inc_angle_f32(const dpc_enc_inc_f32_t *enc, uint32_t count)
{
    const uint32_t period = enc->cfg.counts_per_rev;
    const uint32_t offset = enc->cfg.zero;
    const uint32_t ticks  = (count >= offset) ? count - offset : period - (offset - count);

    /* 乘积小于 2^27、商小于 128。浮点倒数给出的商至多差 1，
     * 以整数乘积校正，得到精确余数而无需在中断中做整除。
     */
    const uint32_t scaled      = ticks * enc->cfg.pole_pairs;
    const uint32_t revolutions = (uint32_t)((dpc_f32_t)scaled * enc->rev_per_count);
    uint32_t       base        = revolutions * period;
    if (base > scaled)
    {
        base -= period;
    }
    uint32_t electrical = scaled - base;
    if (electrical >= period)
    {
        electrical -= period;
    }
    if ((enc->cfg.direction < 0) && (electrical != 0u))
    {
        electrical = period - electrical;
    }
    return DPC_M_TWO_PI_F32 * ((dpc_f32_t)electrical * enc->rev_per_count);
}

dpc_f32_t dpc_enc_inc_run_f32(dpc_enc_inc_f32_t *enc, uint32_t count)
{
    if (enc->valid == 0u)
    {
        enc->previous = count;
        enc->valid    = 1u;
        return 0.0f;
    }
    /* 计数上界 2^20，两个转换及差值均在 int32_t 范围内。 */
    int32_t       delta  = (int32_t)count - (int32_t)enc->previous;
    const int32_t period = (int32_t)enc->cfg.counts_per_rev;
    enc->previous        = count;
    if (delta > period / 2)
    {
        delta -= period;
    }
    else if (delta < -period / 2)
    {
        delta += period;
    }
    else
    {
        /* 未跨越计数器零点。 */
    }
    return (dpc_f32_t)(delta * enc->cfg.direction) * enc->speed_factor;
}
