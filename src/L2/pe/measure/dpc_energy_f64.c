/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_energy_f32.c。 */
/** @file dpc_energy_f64.c
 *  @brief 有限区间电能积分及舍入补偿。
 */
#include "L2/pe/measure/dpc_energy_f64.h"
#include "L0/core/dpc_finite.h"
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
    const dpc_f64_t increment = power * energy->ts;
    const dpc_f64_t high = energy->joule + increment;
    const dpc_f64_t low = dpc_energy_error_f64(energy->joule, increment, high) - energy->compensation;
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
