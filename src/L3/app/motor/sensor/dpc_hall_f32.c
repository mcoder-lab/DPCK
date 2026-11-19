/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_hall_f32.c
 *  @brief 霍尔扇区码、有向相邻边沿与正反转预测。
 */
#include "L3/app/motor/sensor/dpc_hall_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

static uint32_t dpc_priv_hall_sector(uint32_t code)
{
    switch (code)
    {
    case 1u:
        return 0u;
    case 5u:
        return 1u;
    case 4u:
        return 2u;
    case 6u:
        return 3u;
    case 2u:
        return 4u;
    case 3u:
        return 5u;
    default:
        return 6u;
    }
}

static dpc_f32_t dpc_priv_hall_wrap(dpc_f32_t angle)
{
    if (angle < 0.0f)
    {
        angle += DPC_M_TWO_PI_F32;
    }
    else if (angle >= DPC_M_TWO_PI_F32)
    {
        angle -= DPC_M_TWO_PI_F32;
    }
    return angle;
}

dpc_status_t dpc_hall_init_f32(dpc_hall_f32_t *hall, const dpc_hall_cfg_f32_t *cfg)
{
    if (hall == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_hall_f32_t empty = {0};
    *hall                             = empty;
    if ((cfg == NULL) || !dpc_isfinite_f32(cfg->ts) || !dpc_isfinite_f32(cfg->offset) ||
        !dpc_isfinite_f32(cfg->omega_max))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->ts < 1.0e-6f) || (cfg->ts > 1.0e-3f) || (cfg->offset < 0.0f) || (cfg->offset >= DPC_M_TWO_PI_F32) ||
        (cfg->omega_max <= 0.0f) || (cfg->omega_max > 1000.0f) || (cfg->pole_pairs == 0u) || (cfg->pole_pairs > 128u) ||
        (cfg->min_edge_ticks < 2u) || (cfg->min_edge_ticks > 1000u) || (cfg->timeout_ticks <= cfg->min_edge_ticks) ||
        (cfg->timeout_ticks > 10000000u) || ((cfg->direction != 1) && (cfg->direction != -1)))
    {
        return DPC_ERR_RANGE;
    }
    hall->cfg = *cfg;
    return DPC_OK;
}

dpc_status_t dpc_hall_run_f32(dpc_hall_f32_t *hall, uint32_t code)
{
    const uint32_t next = dpc_priv_hall_sector(code);
    if ((next >= 6u) || (hall->valid == 0u && hall->code != 0u))
    {
        hall->valid = 0u;
        return DPC_ERR_STATE;
    }
    if (hall->valid == 0u)
    {
        hall->code  = code;
        hall->ticks = 0u;
        hall->omega = 0.0f;
        hall->base  = dpc_priv_hall_wrap(hall->cfg.offset + (dpc_f32_t)hall->cfg.direction * ((dpc_f32_t)next + 0.5f) *
                                                               (DPC_M_PI_F32 / 3.0f));
        hall->theta = hall->base;
        hall->valid = 1u;
        return DPC_OK;
    }
    if (code != hall->code)
    {
        const uint32_t before = dpc_priv_hall_sector(hall->code);
        const uint32_t delta  = (next + 6u - before) % 6u;
        if ((delta != 1u && delta != 5u) || (hall->ticks < hall->cfg.min_edge_ticks) ||
            (hall->ticks >= hall->cfg.timeout_ticks))
        {
            hall->valid = 0u;
            hall->code  = UINT32_MAX;
            return DPC_ERR_STATE;
        }
        const dpc_f32_t sign = ((delta == 1u) ? 1.0f : -1.0f) * (dpc_f32_t)hall->cfg.direction;
        hall->omega          = sign * (DPC_M_PI_F32 / 3.0f) / ((dpc_f32_t)hall->ticks * hall->cfg.ts);
        if ((hall->omega > hall->cfg.omega_max) || (hall->omega < -hall->cfg.omega_max))
        {
            hall->valid = 0u;
            hall->code  = UINT32_MAX;
            return DPC_ERR_STATE;
        }
        hall->base  = dpc_priv_hall_wrap(hall->cfg.offset + (dpc_f32_t)hall->cfg.direction *
                                                               ((dpc_f32_t)next + ((delta == 1u) ? 0.0f : 1.0f)) *
                                                               (DPC_M_PI_F32 / 3.0f));
        hall->theta = hall->base;
        hall->ticks = 0u;
        hall->code  = code;
    }
    else
    {
        if (hall->ticks < hall->cfg.timeout_ticks)
        {
            ++hall->ticks;
            const dpc_f32_t distance = hall->omega * (dpc_f32_t)hall->ticks * hall->cfg.ts;
            const dpc_f32_t limited  = (distance > DPC_M_PI_F32 / 3.0f)
                                           ? DPC_M_PI_F32 / 3.0f
                                           : ((distance < -DPC_M_PI_F32 / 3.0f) ? -DPC_M_PI_F32 / 3.0f : distance);
            hall->theta              = dpc_priv_hall_wrap(hall->base + limited);
        }
        else
        {
            hall->omega = 0.0f;
        }
    }
    return DPC_OK;
}
