/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_burst_f32.c。 */
/** @file dpc_burst_f64.c
 *  @brief Burst 迟滞和最小驻留参数验证。
 */
#include "L2/pe/modulation/dpc_burst_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

dpc_status_t dpc_burst_init_f64(dpc_burst_f64_t *burst, const dpc_burst_cfg_f64_t *cfg)
{
    if (burst == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_burst_f64_t empty = {0};
    *burst                             = empty;
    if ((cfg == NULL) || !dpc_isfinite_f64(cfg->enter_off) || !dpc_isfinite_f64(cfg->exit_on))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->enter_off < 0.0) || (cfg->enter_off >= cfg->exit_on) || (cfg->exit_on > 1.0) || (cfg->min_on == 0u) ||
        (cfg->min_on > 1000000u) || (cfg->min_off == 0u) || (cfg->min_off > 1000000u))
    {
        return DPC_ERR_RANGE;
    }
    burst->enter_off = cfg->enter_off;
    burst->exit_on   = cfg->exit_on;
    burst->min_on    = cfg->min_on;
    burst->min_off   = cfg->min_off;
    burst->ready     = 1u;
    return DPC_OK;
}
