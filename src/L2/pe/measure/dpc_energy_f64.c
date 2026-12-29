/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_energy_f32.c。 */
/** @file dpc_energy_f64.c
 *  @brief 有限区间电能积分及舍入补偿。
 */
#include "L2/pe/measure/dpc_energy_f64.h"
#include "L0/core/dpc_finite.h"
#include <float.h>
#include <math.h>
#include <stddef.h>

dpc_status_t dpc_energy_init_f64(dpc_energy_f64_t *energy, dpc_f64_t ts)
{
    if (energy == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_energy_f64_t empty = {0};
    *energy = empty;
    if (dpc_isfinite_f64(ts) == 0u)
    {
        return DPC_ERR_PARAM;
    }
    if ((ts < 1.0e-6) || (ts > 0.1))
    {
        return DPC_ERR_RANGE;
    }
    energy->ts = ts;
    return DPC_OK;
}

/* FastTwoSum 按绝对值选择顺序，反向功率抵消后低位也可能大于主值。 */
static dpc_f64_t dpc_energy_error_f64(dpc_f64_t a, dpc_f64_t b, dpc_f64_t sum)
{
    return (fabs(a) >= fabs(b)) ? ((a - sum) + b) : ((b - sum) + a);
}

static inline dpc_status_t dpc_energy_store_f64(dpc_energy_f64_t *energy, dpc_f64_t high, dpc_f64_t low)
{
    const dpc_f64_t sum = high + low;
    const dpc_f64_t tail = dpc_energy_error_f64(high, low, sum);
    /* 主值舍入至边界时，残差的符号决定是否已经越界。 */
    if ((sum > 1.0e9) || (sum < -1.0e9) ||
        ((sum >= 1.0e9) && (tail > 0.0)) || ((sum <= -1.0e9) && (tail < 0.0)))
    {
        energy->joule = (sum > 0.0) ? 1.0e9 : -1.0e9;
        energy->compensation = 0.0;
        energy->saturated = 1u;
        return DPC_ERR_RANGE;
    }
    energy->compensation = -tail;
    energy->joule = sum;
    return DPC_OK;
}

static inline dpc_status_t dpc_energy_add_f64(dpc_energy_f64_t *energy, dpc_f64_t power)
{
    const dpc_f64_t increment = power * energy->ts;
    const dpc_f64_t high = energy->joule + increment;
    const dpc_f64_t low = dpc_energy_error_f64(energy->joule, increment, high) - energy->compensation;
    return dpc_energy_store_f64(energy, high, low);
}

dpc_status_t dpc_energy_run_f64(dpc_energy_f64_t *energy, dpc_f64_t power)
{
    if ((energy == NULL) || (energy->ts <= 0.0))
    {
        return DPC_ERR_STATE;
    }
    if ((dpc_isfinite_f64(power) == 0u) || (power < -1.0e6) || (power > 1.0e6))
    {
        return DPC_ERR_RANGE;
    }
    return dpc_energy_add_f64(energy, power);
}

dpc_f64_t dpc_energy_wh_f64(const dpc_energy_f64_t *energy)
{
    return energy->joule / 3600.0;
}

void dpc_energy_reset_f64(dpc_energy_f64_t *energy)
{
    energy->joule = 0.0;
    energy->compensation = 0.0;
    energy->saturated = 0u;
}

dpc_status_t dpc_energy_split_init_f64(dpc_energy_split_f64_t *meter, dpc_f64_t ts)
{
    if (meter == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_status_t status = dpc_energy_init_f64(&meter->forward, ts);
    meter->reverse = meter->forward;
    return status;
}

dpc_status_t dpc_energy_split_run_f64(dpc_energy_split_f64_t *meter, dpc_f64_t power)
{
    if ((meter == NULL) || (meter->forward.ts <= 0.0) || (meter->reverse.ts <= 0.0))
    {
        return DPC_ERR_STATE;
    }
    if ((dpc_isfinite_f64(power) == 0u) || (fabs(power) > 1.0e6))
    {
        return DPC_ERR_RANGE;
    }
    if (power > 0.0)
    {
        return dpc_energy_add_f64(&meter->forward, power);
    }
    if (power < 0.0)
    {
        return dpc_energy_add_f64(&meter->reverse, -power);
    }
    return DPC_OK;
}

/* Dekker 乘积分解。输入范围保证拆分乘法不会溢出，拆分常数由尾数位数决定。 */
static inline dpc_f64_t dpc_energy_upper_f64(dpc_f64_t x)
{
    const dpc_f64_t splitter = (dpc_f64_t)((1UL << ((DBL_MANT_DIG + 1) / 2)) + 1UL);
    const dpc_f64_t scaled = splitter * x;
    return scaled - (scaled - x);
}

dpc_status_t dpc_energy_split_precise_f64(dpc_energy_split_f64_t *meter, dpc_f64_t power)
{
    if ((meter == NULL) || (meter->forward.ts <= 0.0) || (meter->reverse.ts <= 0.0))
    {
        return DPC_ERR_STATE;
    }
    if ((dpc_isfinite_f64(power) == 0u) || (fabs(power) > 1.0e6))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_f64_t a = fabs(power);
    if (a <= 0.0)
    {
        return DPC_OK;
    }
    dpc_energy_f64_t *energy = (power > 0.0) ? &meter->forward : &meter->reverse;
    const dpc_f64_t b = energy->ts;
    const dpc_f64_t product = a * b;
    const dpc_f64_t ah = dpc_energy_upper_f64(a);
    const dpc_f64_t bh = dpc_energy_upper_f64(b);
    const dpc_f64_t al = a - ah;
    const dpc_f64_t bl = b - bh;
    const dpc_f64_t residual = (((ah * bh - product) + al * bh) + ah * bl) + al * bl;
    const dpc_f64_t high = energy->joule + product;
    const dpc_f64_t low = dpc_energy_error_f64(energy->joule, product, high) - energy->compensation;
    return dpc_energy_store_f64(energy, high, low + residual);
}

dpc_f64_t dpc_energy_split_net_f64(const dpc_energy_split_f64_t *meter)
{
    const dpc_f64_t a = meter->forward.joule;
    const dpc_f64_t b = meter->reverse.joule;
    const dpc_f64_t diff = a - b;
    const dpc_f64_t tail = meter->reverse.compensation - meter->forward.compensation;
    return diff + (dpc_energy_error_f64(a, -b, diff) + tail);
}

void dpc_energy_split_reset_f64(dpc_energy_split_f64_t *meter)
{
    dpc_energy_reset_f64(&meter->forward);
    dpc_energy_reset_f64(&meter->reverse);
}
