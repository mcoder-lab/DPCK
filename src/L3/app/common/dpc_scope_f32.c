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

/** @brief 初始化多通道环形触发示波器并校验深度、预触发、抽取与通道参数。
 *  @details 失败时自动清零实例；成功后处于 IDLE 态，须调用 dpc_scope_arm_f32() 后才开始采样。
 *  @param[out] scope 示波器实例指针（静态分配，零堆内存）。
 *  @param[in]  cfg   录波配置（4<=depth<=256, pre_trigger<depth, 1<=decim<=1000, 1<=ch<=4）。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针或非有限触发门限；DPC_ERR_RANGE 参数越界。
 *  @note 初始化阶段调用；触发电平须为有限浮点值。
 */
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

/** @brief 清空采样指针并武装示波器（进入 ARMED 态等待预触发填满与边沿触发）。
 *  @param[in,out] scope 已初始化的示波器实例。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_STATE 未初始化。
 *  @note 由后台或上位机命令触发调用；重武装会覆写上一帧已完成数据。
 */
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

/** @brief 在快环中推入一拍多通道采样值，执行抽取、边沿检测与后触发采集。
 *  @details
 *    阶段 1：IDLE 或 COMPLETE 态 O(1) 直接返回；
 *    阶段 2：先判抽取分频，满周期后校验全通道有限性再清零计数（防 NaN 错相）；
 *    阶段 3：写入环形缓冲；ARMED 态填满 pre_trigger 后检测上升/下降/立即触发；
 *    阶段 4：TRIGGERED 态收满 post_remaining 后经内存屏障发布 COMPLETE。
 *  @param[in,out] scope   已初始化的示波器实例。
 *  @param[in]     samples 长度为 channel_count 的本拍浮点采样数组。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针或含 NaN/Inf；DPC_ERR_STATE 未初始化。
 *  @note 快环单写者热路径调用。
 */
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

/** @brief 在 ARMED 态执行软件手动强制触发，立即转入后触发采集。
 *  @details 以当前已积累预触发点数（不超过 pre_trigger）为起点锁定 start_idx，无需等待边沿条件。
 *  @param[in,out] scope 处于 ARMED 态的示波器实例。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_STATE 未初始化或非 ARMED 态。
 *  @note 适用于超时未触发时抓拍当前现场波形。
 */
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

/** @brief 安全中止当前录波并将状态机退回 IDLE 态。
 *  @param[in,out] scope 已初始化的示波器实例。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_STATE 未初始化。
 *  @note 可在任意已初始化状态下调用以停止快环写入。
 */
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

/** @brief 按时间顺序读取 COMPLETE 态录波帧中的指定采样点与通道值。
 *  @details 先对 *value 归零兜底，再经内存屏障按 (start_idx + sample_index) % depth 展开环形缓冲。
 *  @param[in]  scope        处于 COMPLETE 态的示波器实例。
 *  @param[in]  sample_index 时间序采样下标，范围 [0, depth - 1]。
 *  @param[in]  channel      通道下标，范围 [0, channel_count - 1]。
 *  @param[out] value        读出的浮点样本值（不可为 NULL）。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_STATE 未完成；DPC_ERR_RANGE 索引越界。
 *  @note 后台导帧或上位机读取调用；在重武装前可重复读取。
 */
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
