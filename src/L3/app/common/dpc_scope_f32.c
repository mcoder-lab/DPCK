/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_scope_f32.c
 *  @brief 多通道静态环形缓冲触发录波器实现。
 *  @details
 *    工作流：IDLE -> arm() -> ARMED(滑动预触发窗口) -> 边沿/立即/强制触发 -> TRIGGERED -> COMPLETE。
 *    跨上下文契约：快环 ISR 写 buffer 并经 DPC_MEM_BARRIER() 发布 COMPLETE；后台读端检查
 *    COMPLETE 后同样经 DPC_MEM_BARRIER() 按时间序读出完整波形帧。
 */
#include "L3/app/common/dpc_scope_f32.h"
#include "L0/core/dpc_barrier.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

/* ============================================================================
 * 1. 初始化与武装（IDLE -> ARMED）
 * ============================================================================ */

dpc_status_t dpc_scope_init_f32(dpc_scope_f32_t *scope, const dpc_scope_cfg_f32_t *cfg)
{
    if (scope == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_scope_f32_t empty = {0};
    *scope                             = empty;
    if ((cfg == NULL) || !dpc_isfinite_f32(cfg->trigger_level))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->depth < 4u) || (cfg->depth > DPC_SCOPE_MAX_DEPTH) || (cfg->pre_trigger >= cfg->depth) ||
        (cfg->decimation == 0u) || (cfg->decimation > 1000u) || (cfg->channel_count == 0u) ||
        (cfg->channel_count > DPC_SCOPE_MAX_CHANNELS) || (cfg->trigger_channel >= cfg->channel_count) ||
        (cfg->trigger_mode > DPC_SCOPE_TRIG_FALLING))
    {
        return DPC_ERR_RANGE;
    }
    scope->trigger_level   = cfg->trigger_level;
    scope->depth           = cfg->depth;
    scope->pre_trigger     = cfg->pre_trigger;
    scope->decimation      = cfg->decimation;
    scope->channel_count   = cfg->channel_count;
    scope->trigger_channel = cfg->trigger_channel;
    scope->trigger_mode    = cfg->trigger_mode;
    scope->state           = DPC_SCOPE_IDLE;
    scope->ready           = 1u;
    return DPC_OK;
}

dpc_status_t dpc_scope_arm_f32(dpc_scope_f32_t *scope)
{
    if (scope == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if (scope->ready == 0u)
    {
        return DPC_ERR_STATE;
    }
    scope->decim_counter  = 0u;
    scope->write_idx      = 0u;
    scope->start_idx      = 0u;
    scope->filled         = 0u;
    scope->post_remaining = scope->depth - scope->pre_trigger;
    scope->prev_trigger   = 0.0f;
    scope->has_prev       = 0u;
    scope->state          = DPC_SCOPE_ARMED;
    return DPC_OK;
}

dpc_status_t dpc_scope_push_f32(dpc_scope_f32_t *scope, const dpc_f32_t *samples)
{
    if ((scope == NULL) || (samples == NULL))
    {
        return DPC_ERR_PARAM;
    }
    if (scope->ready == 0u)
    {
        return DPC_ERR_STATE;
    }
    if ((scope->state == DPC_SCOPE_IDLE) || (scope->state == DPC_SCOPE_COMPLETE))
    {
        return DPC_OK;
    }

    /* 先判断抽取分频，再校验全部通道有限性；若遇 NaN/Inf 不清零分频计数，避免抽样时间轴错相。 */
    if ((scope->decim_counter + 1u) < scope->decimation)
    {
        ++scope->decim_counter;
        return DPC_OK;
    }

    for (uint16_t ch = 0u; ch < scope->channel_count; ++ch)
    {
        if (!dpc_isfinite_f32(samples[ch]))
        {
            return DPC_ERR_PARAM;
        }
    }
    scope->decim_counter = 0u;

    const uint32_t cur_idx = scope->write_idx;
    for (uint16_t ch = 0u; ch < scope->channel_count; ++ch)
    {
        scope->buffer[ch][cur_idx] = samples[ch];
    }
    scope->write_idx = ((cur_idx + 1u) >= scope->depth) ? 0u : (cur_idx + 1u);

    if (scope->state == DPC_SCOPE_ARMED)
    {
        const dpc_f32_t val  = samples[scope->trigger_channel];
        uint16_t        fire = 0u;
        if (scope->filled >= scope->pre_trigger)
        {
            if (scope->trigger_mode == DPC_SCOPE_TRIG_IMMEDIATE)
            {
                fire = 1u;
            }
            else if ((scope->trigger_mode == DPC_SCOPE_TRIG_RISING) && (scope->has_prev != 0u) &&
                     (scope->prev_trigger < scope->trigger_level) && (val >= scope->trigger_level))
            {
                fire = 1u;
            }
            else if ((scope->trigger_mode == DPC_SCOPE_TRIG_FALLING) && (scope->has_prev != 0u) &&
                     (scope->prev_trigger > scope->trigger_level) && (val <= scope->trigger_level))
            {
                fire = 1u;
            }
            else
            {
                /* 未满足触发边沿条件，继续滑动采集预触发窗口。 */
            }
        }
        scope->prev_trigger = val;
        scope->has_prev     = 1u;
        if (scope->filled < scope->depth)
        {
            ++scope->filled;
        }
        if (fire != 0u)
        {
            scope->start_idx      = (cur_idx + scope->depth - scope->pre_trigger) % scope->depth;
            scope->post_remaining = scope->depth - scope->pre_trigger - 1u;
            if (scope->post_remaining == 0u)
            {
                /* 弱序内存架构下先刷出环形缓冲写入，再发布 COMPLETE 完成标志。 */
                DPC_MEM_BARRIER();
                scope->state = DPC_SCOPE_COMPLETE;
            }
            else
            {
                scope->state = DPC_SCOPE_TRIGGERED;
            }
        }
        return DPC_OK;
    }

    if (scope->post_remaining > 0u)
    {
        --scope->post_remaining;
    }
    if (scope->post_remaining == 0u)
    {
        DPC_MEM_BARRIER();
        scope->state = DPC_SCOPE_COMPLETE;
    }
    return DPC_OK;
}

dpc_status_t dpc_scope_force_trigger_f32(dpc_scope_f32_t *scope)
{
    if (scope == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((scope->ready == 0u) || (scope->state != DPC_SCOPE_ARMED))
    {
        return DPC_ERR_STATE;
    }
    /* 以当前已积累的预触发点数（不超过 pre_trigger）为起点立即转入后触发采集。 */
    const uint32_t avail_pre = (scope->filled < scope->pre_trigger) ? scope->filled : scope->pre_trigger;
    scope->start_idx         = (scope->write_idx + scope->depth - avail_pre) % scope->depth;
    scope->post_remaining    = scope->depth - avail_pre;
    if (scope->post_remaining == 0u)
    {
        DPC_MEM_BARRIER();
        scope->state = DPC_SCOPE_COMPLETE;
    }
    else
    {
        scope->state = DPC_SCOPE_TRIGGERED;
    }
    return DPC_OK;
}

dpc_status_t dpc_scope_abort_f32(dpc_scope_f32_t *scope)
{
    if (scope == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if (scope->ready == 0u)
    {
        return DPC_ERR_STATE;
    }
    scope->state = DPC_SCOPE_IDLE;
    return DPC_OK;
}

dpc_status_t dpc_scope_read_f32(const dpc_scope_f32_t *scope, uint32_t sample_index, uint16_t channel,
                                dpc_f32_t *value)
{
    if (value == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *value = 0.0f;
    if (scope == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((scope->ready == 0u) || (scope->state != DPC_SCOPE_COMPLETE))
    {
        return DPC_ERR_STATE;
    }
    if ((sample_index >= scope->depth) || (channel >= scope->channel_count))
    {
        return DPC_ERR_RANGE;
    }
    /* 读取端在观测到 COMPLETE 后执行内存屏障，确保看到 ISR 发布的完整波形数据。 */
    DPC_MEM_BARRIER();
    const uint32_t ring_idx = (scope->start_idx + sample_index) % scope->depth;
    *value                  = scope->buffer[channel][ring_idx];
    return DPC_OK;
}
