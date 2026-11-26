/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_seq.c
 *  @brief 通用电源上电、软启动、停机、故障锁存与受限恢复时序实现。
 *  @details
 *    标准路径：INIT -> SELF_TEST -> PRECHARGE -> SOFTSTART -> RUN -> STOP -> INIT。
 *    保护契约：
 *      1. 任意态检测到 fault_active=1 立即进 FAULT 并撤回所有继电器/PWM 许可；
 *      2. 可恢复故障在冷静期 recovery_delay 后消耗 1 次重试额度重走自检，连续健康运行满
 *         recovery_delay 后豁免历史重试计数；
 *      3. STOP 泄放结束回到 INIT 时若 enable_cmd 仍为高电平，置 require_disarm 防误重启。
 */
#include "L3/app/common/dpc_seq.h"
#include <stddef.h>

/* ============================================================================
 * 1. 内部辅助：状态切换与拍数范围校验
 * ============================================================================ */

static void dpc_seq_enter(dpc_seq_t *seq, uint16_t next_state)
{
    seq->state       = next_state;
    seq->state_ticks = 0u;
}

static uint32_t dpc_seq_tick_ok(uint32_t value)
{
    return ((value >= 1u) && (value <= 1000000u)) ? 1u : 0u;
}

dpc_status_t dpc_seq_init(dpc_seq_t *seq, const dpc_seq_cfg_t *cfg)
{
    if (seq == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_seq_t empty = {0};
    *seq                         = empty;
    if (cfg == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((dpc_seq_tick_ok(cfg->self_test_ticks) == 0u) || (dpc_seq_tick_ok(cfg->precharge_timeout) == 0u) ||
        (dpc_seq_tick_ok(cfg->softstart_timeout) == 0u) || (dpc_seq_tick_ok(cfg->stop_ticks) == 0u) ||
        (dpc_seq_tick_ok(cfg->recovery_delay) == 0u) || (cfg->max_retries > 100u))
    {
        return DPC_ERR_RANGE;
    }
    seq->cfg   = *cfg;
    seq->state = DPC_SEQ_INIT;
    seq->ready = 1u;
    return DPC_OK;
}

dpc_status_t dpc_seq_reset(dpc_seq_t *seq)
{
    if (seq == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if (seq->ready == 0u)
    {
        return DPC_ERR_STATE;
    }
    seq->state          = DPC_SEQ_INIT;
    seq->state_ticks    = 0u;
    seq->retries_used   = 0u;
    seq->timeout_flag   = 0u;
    seq->disarm_req = 0u;
    return DPC_OK;
}

dpc_status_t dpc_seq_step(dpc_seq_t *seq, const dpc_seq_in_t *in, dpc_seq_out_t *out)
{
    if (out == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_seq_out_t safe_off = {0};
    *out                                = safe_off;
    if ((seq == NULL) || (in == NULL))
    {
        return DPC_ERR_PARAM;
    }
    if (seq->ready == 0u)
    {
        return DPC_ERR_STATE;
    }

    if (in->fault_active != 0u)
    {
        if (seq->state != DPC_SEQ_FAULT)
        {
            dpc_seq_enter(seq, DPC_SEQ_FAULT);
        }
    }
    else
    {
        if (seq->state_ticks < UINT32_MAX)
        {
            ++seq->state_ticks;
        }
        switch (seq->state)
        {
        case DPC_SEQ_INIT:
            /* 停机回落或故障复位后若存在防误重启联锁，必须先观测到 enable_cmd==0 才能再次启动。 */
            if (in->enable_cmd == 0u)
            {
                seq->disarm_req = 0u;
            }
            else if (seq->disarm_req == 0u)
            {
                seq->timeout_flag = 0u;
                dpc_seq_enter(seq, DPC_SEQ_SELF_TEST);
            }
            else
            {
                /* 等待上层撤销使能信号以解除防误重启联锁。 */
            }
            break;
        case DPC_SEQ_SELF_TEST:
            if (in->enable_cmd == 0u)
            {
                dpc_seq_enter(seq, DPC_SEQ_INIT);
            }
            else if ((in->self_test_ok != 0u) && (seq->state_ticks >= seq->cfg.self_test_ticks))
            {
                dpc_seq_enter(seq, DPC_SEQ_PRECHARGE);
            }
            else
            {
                /* 继续等待自检满足最小停留拍数与通过条件。 */
            }
            break;
        case DPC_SEQ_PRECHARGE:
            if (in->enable_cmd == 0u)
            {
                dpc_seq_enter(seq, DPC_SEQ_STOP);
            }
            else if (in->precharge_ok != 0u)
            {
                dpc_seq_enter(seq, DPC_SEQ_SOFTSTART);
            }
            else if (seq->state_ticks >= seq->cfg.precharge_timeout)
            {
                seq->timeout_flag = 1u;
                dpc_seq_enter(seq, DPC_SEQ_FAULT);
            }
            else
            {
                /* 预充电进行中。 */
            }
            break;
        case DPC_SEQ_SOFTSTART:
            if (in->enable_cmd == 0u)
            {
                dpc_seq_enter(seq, DPC_SEQ_STOP);
            }
            else if (in->softstart_done != 0u)
            {
                dpc_seq_enter(seq, DPC_SEQ_RUN);
            }
            else if (seq->state_ticks >= seq->cfg.softstart_timeout)
            {
                seq->timeout_flag = 1u;
                dpc_seq_enter(seq, DPC_SEQ_FAULT);
            }
            else
            {
                /* 软启动斜坡进行中。 */
            }
            break;
        case DPC_SEQ_RUN:
            if (in->enable_cmd == 0u)
            {
                dpc_seq_enter(seq, DPC_SEQ_STOP);
            }
            else if ((seq->retries_used > 0u) && (seq->state_ticks >= seq->cfg.recovery_delay))
            {
                /* 持续稳定运行达到冷静期长度后，豁免历史瞬态重试计数，避免长期累积耗尽额度。 */
                seq->retries_used = 0u;
            }
            else
            {
                /* 维持正常闭环运行。 */
            }
            break;
        case DPC_SEQ_STOP:
            if (seq->state_ticks >= seq->cfg.stop_ticks)
            {
                /* 若泄放结束时 enable_cmd 仍为高电平，要求先拉低再拉高方可重启。 */
                seq->disarm_req = (in->enable_cmd != 0u) ? 1u : 0u;
                dpc_seq_enter(seq, DPC_SEQ_INIT);
            }
            break;
        case DPC_SEQ_FAULT:
            if ((in->enable_cmd == 0u) && (in->clear_fault_cmd != 0u))
            {
                seq->retries_used = 0u;
                seq->timeout_flag = 0u;
                dpc_seq_enter(seq, DPC_SEQ_INIT);
            }
            else if ((in->enable_cmd != 0u) && (in->fault_recoverable != 0u) &&
                     (seq->retries_used < seq->cfg.max_retries))
            {
                dpc_seq_enter(seq, DPC_SEQ_RECOVERY);
            }
            else
            {
                /* 保持故障锁存。 */
            }
            break;
        case DPC_SEQ_RECOVERY:
            if (in->enable_cmd == 0u)
            {
                dpc_seq_enter(seq, DPC_SEQ_FAULT);
            }
            else if (seq->state_ticks >= seq->cfg.recovery_delay)
            {
                ++seq->retries_used;
                seq->timeout_flag = 0u;
                dpc_seq_enter(seq, DPC_SEQ_SELF_TEST);
            }
            else
            {
                /* 冷静等待中。 */
            }
            break;
        default:
            dpc_seq_enter(seq, DPC_SEQ_FAULT);
            break;
        }
    }

    out->state         = seq->state;
    out->precharge_en  = (seq->state == DPC_SEQ_PRECHARGE) ? 1u : 0u;
    out->pwm_en        = ((seq->state == DPC_SEQ_SOFTSTART) || (seq->state == DPC_SEQ_RUN)) ? 1u : 0u;
    out->softstart_en  = (seq->state == DPC_SEQ_SOFTSTART) ? 1u : 0u;
    out->fault_latched = ((seq->state == DPC_SEQ_FAULT) || (seq->state == DPC_SEQ_RECOVERY)) ? 1u : 0u;
    out->timeout_fault = seq->timeout_flag;
    out->retries_used  = seq->retries_used;
    return DPC_OK;
}
