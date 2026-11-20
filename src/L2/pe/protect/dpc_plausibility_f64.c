/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_plausibility_f32.c。 */
/** @file dpc_plausibility_f64.c
 *  @brief 单写冗余量差值监测。
 */
#include "L2/pe/protect/dpc_plausibility_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_plausibility_init_f64(dpc_plausibility_f64_t *check,
                                        dpc_f64_t tolerance, dpc_f64_t release,
                                        uint32_t bad_need, uint32_t good_need)
{
    if (check == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_plausibility_f64_t empty = {0};
    *check = empty;
    if ((dpc_isfinite_f64(tolerance) == 0u) || (dpc_isfinite_f64(release) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((tolerance < 0.0) || (tolerance > 1.0e6) ||
        (release < 0.0) || (release > tolerance) ||
        (bad_need == 0u) || (bad_need > 1000000u) ||
        (good_need == 0u) || (good_need > 1000000u))
    {
        return DPC_ERR_RANGE;
    }
    check->tolerance = tolerance;
    check->release = release;
    check->bad_need = bad_need;
    check->good_need = good_need;
    return DPC_OK;
}

uint16_t dpc_plausibility_run_f64(dpc_plausibility_f64_t *check,
                                  dpc_f64_t first, dpc_f64_t second)
{
    if ((dpc_isfinite_f64(first) == 0u) || (dpc_isfinite_f64(second) == 0u))
    {
        check->fault = 1u;
        check->count = 0u;
        return 1u;
    }
    dpc_f64_t difference = first - second;
    difference = (difference < 0.0) ? -difference : difference;
    if (check->fault == 0u)
    {
        if (difference > check->tolerance)
        {
            if (check->count < check->bad_need)
            {
                ++check->count;
            }
            if (check->count == check->bad_need)
            {
                check->fault = 1u;
                check->count = 0u;
            }
        }
        else
        {
            check->count = 0u;
        }
    }
    else if (difference <= check->release)
    {
        if (check->count < check->good_need)
        {
            ++check->count;
        }
        if (check->count == check->good_need)
        {
            check->fault = 0u;
            check->count = 0u;
        }
    }
    else
    {
        check->count = 0u;
    }
    return check->fault;
}
