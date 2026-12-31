/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file    dpc_diag_mailbox_f32.c
 * @brief   跨平台零停机内存诊断邮箱与故障黑匣子录波控制实现。
 */
#include "L3/app/common/dpc_diag_mailbox_f32.h"
#include "L0/core/dpc_barrier.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>
#include <string.h>

static uint32_t dpc_priv_diag_f32_bits(dpc_f32_t val)
{
    uint32_t bits = 0u;
    (void)memcpy(&bits, &val, sizeof(bits));
    return bits;
}

static uint32_t dpc_priv_diag_fnv1a_step(uint32_t hash, uint32_t word)
{
    return (hash ^ word) * UINT32_C(16777619);
}

static uint32_t dpc_priv_diag_compute_checksum(const dpc_diag_mailbox_f32_t *mb)
{
    uint32_t h = UINT32_C(2166136261);
    h          = dpc_priv_diag_fnv1a_step(h, mb->uptime_ticks);
    h          = dpc_priv_diag_fnv1a_step(h, mb->channel_count);
    h          = dpc_priv_diag_fnv1a_step(h, mb->sys_state);
    h          = dpc_priv_diag_fnv1a_step(h, mb->reg_mode);
    h          = dpc_priv_diag_fnv1a_step(h, mb->pwm_permitted);
    h          = dpc_priv_diag_fnv1a_step(h, mb->hw_trip_latched);
    h          = dpc_priv_diag_fnv1a_step(h, mb->fast_seq);
    h          = dpc_priv_diag_fnv1a_step(h, mb->fast_last_cycles);
    h          = dpc_priv_diag_fnv1a_step(h, mb->fast_wcet_cycles);
    for (uint32_t i = 0u; i < DPC_DIAG_MAX_CHANNELS; ++i)
    {
        h = dpc_priv_diag_fnv1a_step(h, dpc_priv_diag_f32_bits(mb->channels[i]));
    }
    h = dpc_priv_diag_fnv1a_step(h, mb->active_faults);
    h = dpc_priv_diag_fnv1a_step(h, mb->fault_trip_count);
    h = dpc_priv_diag_fnv1a_step(h, mb->snap_valid);
    h = dpc_priv_diag_fnv1a_step(h, mb->snap_fault_code);
    h = dpc_priv_diag_fnv1a_step(h, mb->snap_fault_tick);
    h = dpc_priv_diag_fnv1a_step(h, mb->snap_sys_state);
    for (uint32_t i = 0u; i < DPC_DIAG_MAX_CHANNELS; ++i)
    {
        h = dpc_priv_diag_fnv1a_step(h, dpc_priv_diag_f32_bits(mb->snap_channels[i]));
    }
    h = dpc_priv_diag_fnv1a_step(h, mb->scope_state);
    return h;
}

static void dpc_priv_diag_handle_scope_cmd(dpc_diag_mailbox_f32_t *mb, dpc_scope_f32_t *scope)
{
    const uint32_t cmd = mb->cmd_scope;
    if (cmd == DPC_DIAG_SCOPE_CMD_NONE)
    {
        return;
    }
    mb->cmd_scope = DPC_DIAG_SCOPE_CMD_NONE;
    if ((scope == NULL) || (scope->ready == 0u))
    {
        return;
    }

    if (cmd == DPC_DIAG_SCOPE_CMD_ABORT)
    {
        (void)dpc_scope_abort_f32(scope);
        return;
    }
    if (cmd == DPC_DIAG_SCOPE_CMD_FORCE_TRIGGER)
    {
        (void)dpc_scope_force_trigger_f32(scope);
        return;
    }
    if ((cmd == DPC_DIAG_SCOPE_CMD_ARM_IMMEDIATE) || (cmd == DPC_DIAG_SCOPE_CMD_ARM_RISING) ||
        (cmd == DPC_DIAG_SCOPE_CMD_ARM_FALLING))
    {
        dpc_scope_cfg_f32_t scfg;
        scfg.trigger_level   = dpc_isfinite_f32(mb->cmd_trig_level) ? mb->cmd_trig_level : scope->trigger_level;
        scfg.depth           = scope->depth;
        scfg.pre_trigger     = scope->pre_trigger;
        scfg.decimation      = ((mb->cmd_decimation >= 1u) && (mb->cmd_decimation <= 65535u))
                                   ? (uint16_t)mb->cmd_decimation
                                   : scope->decimation;
        scfg.channel_count   = scope->channel_count;
        scfg.trigger_channel = (mb->cmd_trig_channel < (uint32_t)scope->channel_count)
                                   ? (uint16_t)mb->cmd_trig_channel
                                   : scope->trigger_channel;
        if (cmd == DPC_DIAG_SCOPE_CMD_ARM_IMMEDIATE)
        {
            scfg.trigger_mode = DPC_SCOPE_TRIG_IMMEDIATE;
        }
        else if (cmd == DPC_DIAG_SCOPE_CMD_ARM_RISING)
        {
            scfg.trigger_mode = DPC_SCOPE_TRIG_RISING;
        }
        else
        {
            scfg.trigger_mode = DPC_SCOPE_TRIG_FALLING;
        }
        scfg.reserved = 0u;
        if (dpc_scope_init_f32(scope, &scfg) == DPC_OK)
        {
            (void)dpc_scope_arm_f32(scope);
        }
    }
}

/** @brief 初始化零停机诊断邮箱并写入初始稳定校验帧。
 *  @param[out] mb            诊断邮箱实例指针（不可为 NULL）。
 *  @param[in]  channel_count 默认有效遥测通道数，范围 [1, DPC_DIAG_MAX_CHANNELS]。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_RANGE 通道数越界。
 */
dpc_status_t dpc_diag_mailbox_init_f32(dpc_diag_mailbox_f32_t *mb, uint32_t channel_count)
{
    if (mb == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_diag_mailbox_f32_t empty = {0};
    *mb                                       = empty;
    if ((channel_count < 1u) || (channel_count > DPC_DIAG_MAX_CHANNELS))
    {
        return DPC_ERR_RANGE;
    }
    mb->magic          = DPC_DIAG_MAILBOX_MAGIC;
    mb->struct_version = DPC_DIAG_MAILBOX_VERSION;
    mb->channel_count  = channel_count;
    mb->cmd_decimation = 1u;
    mb->checksum       = dpc_priv_diag_compute_checksum(mb);
    mb->seq_begin      = 2u;
    mb->seq_end        = 2u;
    mb->ready          = 1u;
    DPC_MEM_BARRIER();
    return DPC_OK;
}

/** @brief 推进一拍诊断邮箱更新：消费录波指令、采样预触发黑匣子并无锁发布遥测快照。
 *  @param[in,out] mb    已初始化的诊断邮箱实例（单写者）。
 *  @param[in]     in    本拍遥测、WCET 与故障输入（不可为 NULL）。
 *  @param[in,out] scope 可选关联的 dpc_scope_f32_t 实例（允许为 NULL）。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_RANGE 输入通道数越界；DPC_ERR_STATE 未初始化。
 */
dpc_status_t dpc_diag_mailbox_step_f32(dpc_diag_mailbox_f32_t *mb, const dpc_diag_mailbox_in_f32_t *in,
                                       dpc_scope_f32_t *scope)
{
    if ((mb == NULL) || (in == NULL))
    {
        return DPC_ERR_PARAM;
    }
    if ((mb->ready == 0u) || (mb->magic != DPC_DIAG_MAILBOX_MAGIC))
    {
        return DPC_ERR_STATE;
    }
    if ((in->channel_count < 1u) || (in->channel_count > DPC_DIAG_MAX_CHANNELS))
    {
        return DPC_ERR_RANGE;
    }

    dpc_priv_diag_handle_scope_cmd(mb, scope);

    if ((scope != NULL) && (scope->ready != 0u))
    {
        dpc_f32_t scope_ch[DPC_SCOPE_MAX_CHANNELS];
        for (uint32_t i = 0u; i < DPC_SCOPE_MAX_CHANNELS; ++i)
        {
            const dpc_f32_t v = (i < in->channel_count) ? in->channels[i] : 0.0f;
            scope_ch[i]       = dpc_isfinite_f32(v) ? v : 0.0f;
        }
        (void)dpc_scope_push_f32(scope, scope_ch);
    }

    const uint32_t fault_edge = (uint32_t)((mb->prev_faults == 0u) && (in->active_faults != 0u));
    if (fault_edge != 0u)
    {
        ++mb->fault_trip_count;
        if ((scope != NULL) && (scope->ready != 0u) && (scope->state == DPC_SCOPE_ARMED))
        {
            (void)dpc_scope_force_trigger_f32(scope);
        }
    }

    /* 双序号写锁：先把 seq_begin 置为奇数表示正在修改，写完并插入屏障后再推进到下一个非零偶数。 */
    uint32_t writing_seq = mb->seq_end + 1u;
    if ((writing_seq & 1u) == 0u)
    {
        ++writing_seq;
    }
    mb->seq_begin = writing_seq;
    DPC_MEM_BARRIER();

    ++mb->uptime_ticks;
    mb->channel_count     = in->channel_count;
    mb->sys_state         = in->sys_state;
    mb->reg_mode          = in->reg_mode;
    mb->pwm_permitted     = (in->pwm_permitted != 0u) ? 1u : 0u;
    mb->hw_trip_latched   = (in->hw_trip_latched != 0u) ? 1u : 0u;
    mb->fast_seq          = in->fast_seq;
    mb->fast_last_cycles  = in->fast_last_cycles;
    mb->fast_wcet_cycles  = in->fast_wcet_cycles;
    mb->active_faults     = in->active_faults;
    for (uint32_t i = 0u; i < DPC_DIAG_MAX_CHANNELS; ++i)
    {
        mb->channels[i] = (i < in->channel_count) ? in->channels[i] : 0.0f;
    }

    if ((fault_edge != 0u) && (mb->snap_valid == 0u))
    {
        mb->snap_valid      = 1u;
        mb->snap_fault_code = in->active_faults;
        mb->snap_fault_tick = mb->uptime_ticks;
        mb->snap_sys_state  = in->sys_state;
        for (uint32_t i = 0u; i < DPC_DIAG_MAX_CHANNELS; ++i)
        {
            mb->snap_channels[i] = mb->channels[i];
        }
    }

    mb->scope_state = ((scope != NULL) && (scope->ready != 0u)) ? (uint32_t)scope->state : 0u;
    mb->checksum    = dpc_priv_diag_compute_checksum(mb);

    uint32_t stable_seq = writing_seq + 1u;
    if (stable_seq == 0u)
    {
        stable_seq = 2u;
    }
    DPC_MEM_BARRIER();
    mb->seq_end = stable_seq;
    DPC_MEM_BARRIER();
    mb->seq_begin   = stable_seq;
    mb->prev_faults = in->active_faults;
    return DPC_OK;
}

/** @brief 清除首次故障黑匣子快照并重新计算稳定帧校验和。
 *  @param[in,out] mb 已初始化的诊断邮箱实例。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_STATE 未初始化。
 */
dpc_status_t dpc_diag_mailbox_clear_fault_snap_f32(dpc_diag_mailbox_f32_t *mb)
{
    if (mb == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((mb->ready == 0u) || (mb->magic != DPC_DIAG_MAILBOX_MAGIC))
    {
        return DPC_ERR_STATE;
    }

    uint32_t writing_seq = mb->seq_end + 1u;
    if ((writing_seq & 1u) == 0u)
    {
        ++writing_seq;
    }
    mb->seq_begin = writing_seq;
    DPC_MEM_BARRIER();

    mb->snap_valid      = 0u;
    mb->snap_fault_code = 0u;
    mb->snap_fault_tick = 0u;
    mb->snap_sys_state  = 0u;
    for (uint32_t i = 0u; i < DPC_DIAG_MAX_CHANNELS; ++i)
    {
        mb->snap_channels[i] = 0.0f;
    }
    mb->checksum = dpc_priv_diag_compute_checksum(mb);

    uint32_t stable_seq = writing_seq + 1u;
    if (stable_seq == 0u)
    {
        stable_seq = 2u;
    }
    DPC_MEM_BARRIER();
    mb->seq_end = stable_seq;
    DPC_MEM_BARRIER();
    mb->seq_begin = stable_seq;
    return DPC_OK;
}

/** @brief 校验后台直读捕获的诊断邮箱快照帧完整性。
 *  @param[in] snapshot 待校验的邮箱快照指针。
 *  @return DPC_OK 帧一致；DPC_ERR_PARAM 空指针；DPC_ERR_STATE 魔数或序号撕裂；DPC_ERR_NUMERIC 校验和失配。
 */
dpc_status_t dpc_diag_mailbox_verify_snapshot_f32(const dpc_diag_mailbox_f32_t *snapshot)
{
    if (snapshot == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((snapshot->magic != DPC_DIAG_MAILBOX_MAGIC) || (snapshot->struct_version != DPC_DIAG_MAILBOX_VERSION))
    {
        return DPC_ERR_STATE;
    }
    if ((snapshot->seq_begin == 0u) || ((snapshot->seq_begin & 1u) != 0u) ||
        (snapshot->seq_begin != snapshot->seq_end))
    {
        return DPC_ERR_STATE;
    }
    if (dpc_priv_diag_compute_checksum(snapshot) != snapshot->checksum)
    {
        return DPC_ERR_NUMERIC;
    }
    return DPC_OK;
}
