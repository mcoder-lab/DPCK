/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_hall_f32.c
 *  @brief 三路 120° 霍尔扇区码解码、有向相邻边沿测速与正反转角度外推实现。
 *  @details
 *    1. 支持默认标准 120° 霍尔序列（1->5->4->6->2->3）及用户自定义 hall_map[8] 映射表；
 *    2. 扇区内按 theta = wrap(base + clamp(omega * t, -pi/3, +pi/3)) 线性外推电角度；
 *    3. 静止超时（ticks >= timeout_ticks）时将 omega 归零；再次起动遇到合法相邻沿时作为
 *       重同步基准沿（重锚定边界、omega 保持 0、返回 DPC_OK），彻底消除停机重启故障锁死。
 */
#include "L3/app/motor/sensor/dpc_hall_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

/* 默认 120° 霍尔码到扇区号 [0..5] 的查找表；0 与 7 为非法编码（映射为 6）。 */
static const uint8_t s_dpc_hall_default_map[8] = {6u, 0u, 4u, 5u, 2u, 1u, 3u, 6u};

/* 将任意电角度归约至 [0, 2π) 区间（增量步长 <= π/3，单次加减即可闭合）。 */
static dpc_f32_t dpc_priv_hall_wrap(dpc_f32_t angle)
{
    while (angle < 0.0f)
    {
        angle += DPC_M_TWO_PI_F32;
    }
    while (angle >= DPC_M_TWO_PI_F32)
    {
        angle -= DPC_M_TWO_PI_F32;
    }
    return angle;
}

/* 校验并装填霍尔码→扇区映射表：全 0 自动填充默认表；自定义表必须恰为 {0..5} 的置换且 [0]/[7] 非法。 */
static uint16_t dpc_priv_hall_load_map(uint8_t dest[8], const uint8_t src[8])
{
    uint16_t all_zero = 1u;
    for (uint32_t i = 0u; i < 8u; ++i)
    {
        if (src[i] != 0u)
        {
            all_zero = 0u;
            break;
        }
    }
    if (all_zero != 0u)
    {
        for (uint32_t i = 0u; i < 8u; ++i)
        {
            dest[i] = s_dpc_hall_default_map[i];
        }
        return 1u;
    }
    if ((src[0] < 6u) || (src[7] < 6u))
    {
        return 0u;
    }
    uint32_t seen_mask = 0u;
    for (uint32_t code = 1u; code <= 6u; ++code)
    {
        if (src[code] >= 6u)
        {
            return 0u;
        }
        seen_mask |= (UINT32_C(1) << src[code]);
    }
    if (seen_mask != UINT32_C(0x3F))
    {
        return 0u;
    }
    for (uint32_t i = 0u; i < 8u; ++i)
    {
        dest[i] = src[i];
    }
    return 1u;
}

static uint32_t dpc_priv_hall_sector(const dpc_hall_f32_t *hall, uint32_t code)
{
    return (code < 8u) ? (uint32_t)hall->cfg.hall_map[code] : 6u;
}

/* ============================================================================
 * 1. 初始化与状态复位
 * ============================================================================ */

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
        (cfg->omega_max <= 0.0f) || (cfg->omega_max > 100000.0f) || (cfg->pole_pairs == 0u) ||
        (cfg->pole_pairs > 128u) || (cfg->min_edge_ticks < 2u) || (cfg->min_edge_ticks > 1000u) ||
        (cfg->timeout_ticks <= cfg->min_edge_ticks) || (cfg->timeout_ticks > 10000000u) ||
        ((cfg->direction != 1) && (cfg->direction != -1)))
    {
        return DPC_ERR_RANGE;
    }
    hall->cfg = *cfg;
    if (dpc_priv_hall_load_map(hall->cfg.hall_map, cfg->hall_map) == 0u)
    {
        *hall = empty;
        return DPC_ERR_RANGE;
    }
    hall->ready = 1u;
    return DPC_OK;
}

dpc_status_t dpc_hall_reset_f32(dpc_hall_f32_t *hall)
{
    if (hall == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if (hall->ready == 0u)
    {
        return DPC_ERR_STATE;
    }
    hall->base  = 0.0f;
    hall->theta = 0.0f;
    hall->omega = 0.0f;
    hall->code  = 0u;
    hall->ticks = 0u;
    hall->valid = 0u;
    return DPC_OK;
}

/* ============================================================================
 * 2. 快环霍尔步进解码与角度外推
 * ============================================================================ */

dpc_status_t dpc_hall_run_f32(dpc_hall_f32_t *hall, uint32_t code)
{
    if (hall == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if (hall->ready == 0u)
    {
        return DPC_ERR_STATE;
    }

    const uint32_t next = dpc_priv_hall_sector(hall, code);
    /* 非法霍尔码（0/7 或越界）或已处于故障锁存态（valid==0 且 code!=0）均保持故障。 */
    if ((next >= 6u) || ((hall->valid == 0u) && (hall->code != 0u)))
    {
        hall->valid = 0u;
        hall->code  = UINT32_MAX;
        return DPC_ERR_STATE;
    }

    /* 首帧合法霍尔码：将电角度置于扇区中点（+30°），等待首个扇区沿锚定边界。 */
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

    /* 检测到扇区跳变沿：校验相邻性与边沿间隔，更新边界角与电角速度。 */
    if (code != hall->code)
    {
        const uint32_t before = dpc_priv_hall_sector(hall, hall->code);
        const uint32_t delta  = (next + 6u - before) % 6u;
        /* 仅允许相邻扇区跳变（delta=1 正向 / delta=5 反向），且间隔不得短于防毛刺下限。 */
        if (((delta != 1u) && (delta != 5u)) || (hall->ticks < hall->cfg.min_edge_ticks))
        {
            hall->valid = 0u;
            hall->code  = UINT32_MAX;
            return DPC_ERR_STATE;
        }

        const dpc_f32_t boundary = dpc_priv_hall_wrap(
            hall->cfg.offset + (dpc_f32_t)hall->cfg.direction *
                                   ((dpc_f32_t)next + ((delta == 1u) ? 0.0f : 1.0f)) * (DPC_M_PI_F32 / 3.0f));

        if (hall->ticks >= hall->cfg.timeout_ticks)
        {
            /* 静止超时后重新起动：该沿仅作为重同步基准沿，不拿饱和计时求虚假转速，也不锁死故障。 */
            hall->omega = 0.0f;
        }
        else
        {
            /* 正常相邻沿测速：omega_e = sign * (π/3) / (ticks * Ts)。 */
            const dpc_f32_t sign = ((delta == 1u) ? 1.0f : -1.0f) * (dpc_f32_t)hall->cfg.direction;
            const dpc_f32_t est  = sign * (DPC_M_PI_F32 / 3.0f) / ((dpc_f32_t)hall->ticks * hall->cfg.ts);
            if ((est > hall->cfg.omega_max) || (est < -hall->cfg.omega_max))
            {
                hall->valid = 0u;
                hall->code  = UINT32_MAX;
                return DPC_ERR_STATE;
            }
            hall->omega = est;
        }

        hall->base  = boundary;
        hall->theta = boundary;
        hall->ticks = 0u;
        hall->code  = code;
    }
    else
    {
        /* 仍停留于当前扇区：在 timeout_ticks 内用上沿速度做线性角度插值，限幅在 ±60° 扇区宽内。 */
        if (hall->ticks < hall->cfg.timeout_ticks)
        {
            ++hall->ticks;
            const dpc_f32_t distance = hall->omega * (dpc_f32_t)hall->ticks * hall->cfg.ts;
            const dpc_f32_t half_sec = DPC_M_PI_F32 / 3.0f;
            const dpc_f32_t limited  = (distance > half_sec)
                                           ? half_sec
                                           : ((distance < -half_sec) ? -half_sec : distance);
            hall->theta              = dpc_priv_hall_wrap(hall->base + limited);
        }
        else
        {
            /* 停留超过超时阈值，判定电机已静止并将估计转速归零。 */
            hall->omega = 0.0f;
        }
    }
    return DPC_OK;
}
