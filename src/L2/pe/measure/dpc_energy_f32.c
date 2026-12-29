/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_energy_f32.c
 *  @brief 有限区间电能积分及舍入补偿。
 */
#include "L2/pe/measure/dpc_energy_f32.h"
#include "L0/core/dpc_finite.h"
#include <float.h>
#include <math.h>
#include <stddef.h>

dpc_status_t dpc_energy_init_f32(dpc_energy_f32_t *energy, dpc_f32_t ts)
{
    if (energy == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_energy_f32_t empty = {0};
    *energy = empty;
    if (dpc_isfinite_f32(ts) == 0u)
    {
        return DPC_ERR_PARAM;
    }
    if ((ts < 1.0e-6f) || (ts > 0.1f))
    {
        return DPC_ERR_RANGE;
    }
    energy->ts = ts;
    return DPC_OK;
}

/* FastTwoSum 按绝对值选择顺序，反向功率抵消后低位也可能大于主值。 */
static dpc_f32_t dpc_energy_error_f32(dpc_f32_t a, dpc_f32_t b, dpc_f32_t sum)
{
    return (fabsf(a) >= fabsf(b)) ? ((a - sum) + b) : ((b - sum) + a);
}

static inline dpc_status_t dpc_energy_store_f32(dpc_energy_f32_t *energy, dpc_f32_t high, dpc_f32_t low)
{
    const dpc_f32_t sum = high + low;
    const dpc_f32_t tail = dpc_energy_error_f32(high, low, sum);
    /* 主值舍入至边界时，残差的符号决定是否已经越界。 */
    if ((sum > 1.0e9f) || (sum < -1.0e9f) ||
        ((sum >= 1.0e9f) && (tail > 0.0f)) || ((sum <= -1.0e9f) && (tail < 0.0f)))
    {
        energy->joule = (sum > 0.0f) ? 1.0e9f : -1.0e9f;
        energy->compensation = 0.0f;
        energy->saturated = 1u;
        return DPC_ERR_RANGE;
    }
    energy->compensation = -tail;
    energy->joule = sum;
    return DPC_OK;
}

static inline dpc_status_t dpc_energy_add_f32(dpc_energy_f32_t *energy, dpc_f32_t power)
{
    const dpc_f32_t increment = power * energy->ts;
    const dpc_f32_t high = energy->joule + increment;
    const dpc_f32_t low = dpc_energy_error_f32(energy->joule, increment, high) - energy->compensation;
    return dpc_energy_store_f32(energy, high, low);
}

dpc_status_t dpc_energy_run_f32(dpc_energy_f32_t *energy, dpc_f32_t power)
{
    if ((energy == NULL) || (energy->ts <= 0.0f))
    {
        return DPC_ERR_STATE;
    }
    if ((dpc_isfinite_f32(power) == 0u) || (power < -1.0e6f) || (power > 1.0e6f))
    {
        return DPC_ERR_RANGE;
    }
    return dpc_energy_add_f32(energy, power);
}

dpc_f32_t dpc_energy_wh_f32(const dpc_energy_f32_t *energy)
{
    return energy->joule / 3600.0f;
}

void dpc_energy_reset_f32(dpc_energy_f32_t *energy)
{
    energy->joule = 0.0f;
    energy->compensation = 0.0f;
    energy->saturated = 0u;
}

dpc_status_t dpc_energy_split_init_f32(dpc_energy_split_f32_t *meter, dpc_f32_t ts)
{
    if (meter == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_status_t status = dpc_energy_init_f32(&meter->forward, ts);
    meter->reverse = meter->forward;
    return status;
}

dpc_status_t dpc_energy_split_run_f32(dpc_energy_split_f32_t *meter, dpc_f32_t power)
{
    if ((meter == NULL) || (meter->forward.ts <= 0.0f) || (meter->reverse.ts <= 0.0f))
    {
        return DPC_ERR_STATE;
    }
    if ((dpc_isfinite_f32(power) == 0u) || (fabsf(power) > 1.0e6f))
    {
        return DPC_ERR_RANGE;
    }
    if (power > 0.0f)
    {
        return dpc_energy_add_f32(&meter->forward, power);
    }
    if (power < 0.0f)
    {
        return dpc_energy_add_f32(&meter->reverse, -power);
    }
    return DPC_OK;
}

/* Dekker 乘积分解。输入范围保证拆分乘法不会溢出，拆分常数由尾数位数决定。 */
static inline dpc_f32_t dpc_energy_upper_f32(dpc_f32_t x)
{
    const dpc_f32_t splitter = (dpc_f32_t)((1UL << ((FLT_MANT_DIG + 1) / 2)) + 1UL);
    const dpc_f32_t scaled = splitter * x;
    return scaled - (scaled - x);
}

dpc_status_t dpc_energy_split_precise_f32(dpc_energy_split_f32_t *meter, dpc_f32_t power)
{
    if ((meter == NULL) || (meter->forward.ts <= 0.0f) || (meter->reverse.ts <= 0.0f))
    {
        return DPC_ERR_STATE;
    }
    if ((dpc_isfinite_f32(power) == 0u) || (fabsf(power) > 1.0e6f))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_f32_t a = fabsf(power);
    if (a <= 0.0f)
    {
        return DPC_OK;
    }
    dpc_energy_f32_t *energy = (power > 0.0f) ? &meter->forward : &meter->reverse;
    const dpc_f32_t b = energy->ts;
    const dpc_f32_t product = a * b;
    const dpc_f32_t ah = dpc_energy_upper_f32(a);
    const dpc_f32_t bh = dpc_energy_upper_f32(b);
    const dpc_f32_t al = a - ah;
    const dpc_f32_t bl = b - bh;
    const dpc_f32_t residual = (((ah * bh - product) + al * bh) + ah * bl) + al * bl;
    const dpc_f32_t high = energy->joule + product;
    const dpc_f32_t low = dpc_energy_error_f32(energy->joule, product, high) - energy->compensation;
    return dpc_energy_store_f32(energy, high, low + residual);
}

dpc_f32_t dpc_energy_split_net_f32(const dpc_energy_split_f32_t *meter)
{
    const dpc_f32_t a = meter->forward.joule;
    const dpc_f32_t b = meter->reverse.joule;
    const dpc_f32_t diff = a - b;
    const dpc_f32_t tail = meter->reverse.compensation - meter->forward.compensation;
    return diff + (dpc_energy_error_f32(a, -b, diff) + tail);
}

void dpc_energy_split_reset_f32(dpc_energy_split_f32_t *meter)
{
    dpc_energy_reset_f32(&meter->forward);
    dpc_energy_reset_f32(&meter->reverse);
}
