/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_scope_f32.c
 *  @brief 多通道静态环形缓冲触发录波器实现。
 */
#include "L3/app/common/dpc_scope_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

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

    ++scope->decim_counter;
    if (scope->decim_counter < scope->decimation)
    {
        return DPC_OK;
    }
    scope->decim_counter = 0u;

    for (uint16_t ch = 0u; ch < scope->channel_count; ++ch)
    {
        if (!dpc_isfinite_f32(samples[ch]))
        {
            return DPC_ERR_PARAM;
        }
    }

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
            scope->state          = (scope->post_remaining == 0u) ? DPC_SCOPE_COMPLETE : DPC_SCOPE_TRIGGERED;
        }
        return DPC_OK;
    }

    if (scope->post_remaining > 0u)
    {
        --scope->post_remaining;
    }
    if (scope->post_remaining == 0u)
    {
        scope->state = DPC_SCOPE_COMPLETE;
    }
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
    const uint32_t ring_idx = (scope->start_idx + sample_index) % scope->depth;
    *value                  = scope->buffer[channel][ring_idx];
    return DPC_OK;
}
