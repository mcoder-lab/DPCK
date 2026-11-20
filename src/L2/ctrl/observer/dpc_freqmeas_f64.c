/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_freqmeas_f32.c。 */
/** @file dpc_freqmeas_f64.c
 *  @brief 周期有效性门限和硬超时；禁止把第一次上升交越当整周期。
 */
#include "L2/ctrl/observer/dpc_freqmeas_f64.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>
dpc_status_t dpc_freqmeas_init_f64(dpc_freqmeas_f64_t *freq, const dpc_freqmeas_cfg_f64_t *cfg)
{
    if (freq == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_freqmeas_f64_t empty = {0};
    *freq = empty;
    if ((cfg == NULL) || (dpc_isfinite_f64(cfg->ts) == 0u) ||
        (dpc_isfinite_f64(cfg->hysteresis) == 0u) ||
        (dpc_isfinite_f64(cfg->min_hz) == 0u) || (dpc_isfinite_f64(cfg->max_hz) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->ts < 1.0e-6) || (cfg->ts > 0.01) ||
        (cfg->hysteresis <= 0.0) || (cfg->hysteresis > 100.0) ||
        (cfg->min_hz < 1.0) || (cfg->min_hz >= cfg->max_hz) || (cfg->max_hz > 1000.0) ||
        (cfg->max_hz*cfg->ts > 0.25) ||
        (cfg->timeout < 4u) || (cfg->timeout > 1000000u) ||
        ((dpc_f64_t)cfg->timeout * cfg->ts * cfg->min_hz < 1.0))
    {
        return DPC_ERR_RANGE;
    }
    freq->inv_ts = 1.0/cfg->ts;
    freq->hysteresis = cfg->hysteresis;
    freq->min_hz = cfg->min_hz;
    freq->max_hz = cfg->max_hz;
    freq->timeout = cfg->timeout;
    freq->ready = 1u;
    return DPC_OK;
}
dpc_status_t dpc_freqmeas_run_f64(dpc_freqmeas_f64_t *freq, dpc_f64_t sample)
{
    if ((freq == NULL) || (freq->ready == 0u))
    {
        return DPC_ERR_STATE;
    }
    if ((dpc_isfinite_f64(sample) == 0u) || (sample > 1.0e6) || (sample < -1.0e6))
    {
        dpc_freqmeas_reset_f64(freq);
        return DPC_ERR_RANGE;
    }
    if ((freq->started != 0u) && (freq->ticks < freq->timeout))
    {
        ++freq->ticks;
    }
    if ((freq->started != 0u) && (freq->ticks >= freq->timeout))
    {
        freq->valid = 0u;
        freq->started = 0u;
        freq->hz = 0.0;
    }
    if ((freq->positive == 0u) && (sample >= freq->hysteresis))
    {
        freq->positive = 1u;
        if (freq->started != 0u)
        {
            const dpc_f64_t hz = freq->inv_ts/(dpc_f64_t)freq->ticks;
            if ((hz >= freq->min_hz) && (hz <= freq->max_hz))
            {
                freq->hz = hz;
                freq->valid = 1u;
            }
            else
            {
                freq->hz = 0.0;
                freq->valid = 0u;
            }
        }
        freq->started = 1u;
        freq->ticks = 0u;
    }
    else if ((freq->positive != 0u) && (sample <= -freq->hysteresis))
    {
        freq->positive = 0u;
    }
    return DPC_OK;
}
void dpc_freqmeas_reset_f64(dpc_freqmeas_f64_t *freq)
{
    freq->ticks = 0u;
    freq->positive = 0u;
    freq->started = 0u;
    freq->valid = 0u;
    freq->hz = 0.0;
}
