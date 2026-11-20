/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_relay_tune_f32.c。 */
/** @file dpc_relay_tune_f64.c
 *  @brief relay feedback 波峰波谷/切换计量，防止短周期噪声。
 */
#include "L2/ctrl/observer/dpc_relay_tune_f64.h"
#include "L0/core/dpc_finite.h"
#include "L1/math/dpc_const_f64.h"
#include <stddef.h>
dpc_status_t dpc_relay_tune_init_f64(dpc_relay_tune_f64_t *tune,
                                      const dpc_relay_tune_cfg_f64_t *cfg)
{
    if (tune == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_relay_tune_f64_t empty = {0};
    *tune = empty;
    if ((cfg == NULL) || (dpc_isfinite_f64(cfg->ts) == 0u) ||
        (dpc_isfinite_f64(cfg->amplitude) == 0u) ||
        (dpc_isfinite_f64(cfg->hysteresis) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->ts < 1.0e-6) || (cfg->ts > 0.1) ||
        (cfg->amplitude < 1.0e-4) || (cfg->amplitude > 100.0) ||
        (cfg->hysteresis <= 0.0) || (cfg->hysteresis > 100.0) ||
        (cfg->cycles < 2u) || (cfg->cycles > 32u) ||
        (cfg->min_dwell < 4u) || (cfg->min_dwell > 4096u))
    {
        return DPC_ERR_RANGE;
    }
    tune->ts = cfg->ts;
    tune->amplitude = cfg->amplitude;
    tune->hysteresis = cfg->hysteresis;
    tune->target_half = (uint16_t)(2u*cfg->cycles);
    tune->min_dwell = cfg->min_dwell;
    tune->ready = 1u;
    tune->high = 1u;
    return DPC_OK;
}
dpc_status_t dpc_relay_tune_run_f64(dpc_relay_tune_f64_t *tune, dpc_f64_t reference,
                                     dpc_f64_t measured, dpc_f64_t *command)
{
    if (command == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *command = 0.0;
    if ((tune == NULL) || (tune->ready == 0u) || (tune->done != 0u))
    {
        return DPC_ERR_STATE;
    }
    if ((dpc_isfinite_f64(reference) == 0u) || (dpc_isfinite_f64(measured) == 0u) ||
        (reference < -1.0e4) || (reference > 1.0e4) ||
        (measured < -1.0e4) || (measured > 1.0e4))
    {
        dpc_relay_tune_reset_f64(tune);
        tune->done = 1u;
        return DPC_ERR_RANGE;
    }
    const dpc_f64_t err = reference-measured;
    const uint16_t toggle = ((tune->high != 0u) && (err <= -tune->hysteresis)) ||
                            ((tune->high == 0u) && (err >= tune->hysteresis));
    if (tune->ticks < 10000000u)
    {
        ++tune->ticks;
    }
    if ((toggle != 0u) && (tune->ticks >= tune->min_dwell))
    {
        tune->high = (tune->high == 0u) ? 1u : 0u;
        if (tune->started == 0u)
        {
            /* 首次切换可能发生在不完整半周期中，不纳入周期平均。 */
            tune->started = 1u;
        }
        else if (tune->started == 1u)
        {
            /* 第二次切换才有完整半周期起点，开始统计输出振幅。 */
            tune->started = 2u;
            tune->max_y = measured;
            tune->min_y = measured;
        }
        else if (tune->half_cycles < tune->target_half)
        {
            tune->total += tune->ticks;
            ++tune->half_cycles;
        }
        tune->ticks = 0u;
    }
    if (tune->started == 2u)
    {
        if (measured > tune->max_y)
        {
            tune->max_y = measured;
        }
        if (measured < tune->min_y)
        {
            tune->min_y = measured;
        }
    }
    if (tune->half_cycles >= tune->target_half)
    {
        tune->done = 1u;
        return DPC_OK;
    }
    *command = (tune->high != 0u) ? tune->amplitude : -tune->amplitude;
    return DPC_OK;
}
dpc_status_t dpc_relay_tune_finish_f64(dpc_relay_tune_f64_t *tune)
{
    if ((tune == NULL) || (tune->done == 0u) ||
        (tune->half_cycles != tune->target_half) || (tune->total == 0u))
    {
        return DPC_ERR_STATE;
    }
    const dpc_f64_t amplitude = 0.5*(tune->max_y-tune->min_y);
    if ((amplitude <= 1.0e-6) || (dpc_isfinite_f64(amplitude) == 0u))
    {
        return DPC_ERR_NUMERIC;
    }
    /* 临界增益使用注入 relay 幅度 h 与被测振荡半幅 a，不能混用。 */
    tune->ku = 4.0*tune->amplitude/(DPC_M_PI_F64*amplitude);
    tune->tu = 2.0*tune->ts*(dpc_f64_t)tune->total/(dpc_f64_t)tune->half_cycles;
    return DPC_OK;
}
void dpc_relay_tune_reset_f64(dpc_relay_tune_f64_t *tune)
{
    tune->max_y = 0.0;
    tune->min_y = 0.0;
    tune->ku = 0.0;
    tune->tu = 0.0;
    tune->ticks = 0u;
    tune->total = 0u;
    tune->half_cycles = 0u;
    tune->started = 0u;
    tune->high = 1u;
    tune->done = 0u;
}
