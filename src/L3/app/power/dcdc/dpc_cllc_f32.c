/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_cllc_f32.c
 *  @brief 双向 CLLC 谐振变换器：正反向 PFM+PSM、换向消磁死区驻留与互斥 SR 门控实现。
 *  @details
 *    控制架构：
 *      1. 正向（FORWARD）：原边桥为主动逆变桥（pri_pwm_en=1），副边桥可按负载开启同步整流
 *         （sec_sr_enable），闭环稳压目标为 v_sec；
 *      2. 反向（REVERSE）：副边桥为主动逆变桥（sec_pwm_en=1），原边桥可按负载开启同步整流
 *         （pri_sr_enable），闭环稳压目标为 v_pri；
 *      3. 换向消磁驻留（DEAD_DWELL）：运行中方向切换时立即封锁双侧全部 PWM 与 SR，复位 PI 与频率
 *         至 freq_max，驻留 reversal_dwell_ticks 拍让谐振腔自然消磁后再以预偏置斜坡重启新方向。
 */
#include "L3/app/power/dcdc/dpc_cllc_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

static dpc_f32_t dpc_priv_cllc_clamp(dpc_f32_t x, dpc_f32_t lo, dpc_f32_t hi)
{
    if (x < lo)
    {
        return lo;
    }
    if (x > hi)
    {
        return hi;
    }
    return x;
}

static void dpc_priv_cllc_reset_loops(dpc_cllc_f32_t *cllc)
{
    (void)dpc_softstart_run_f32(&cllc->start, 0.0f, 0u);
    dpc_pi_reset_f32(&cllc->voltage, cllc->psm_split);
    cllc->frequency.frequency = cllc->frequency.freq_max;
    cllc->sr_active           = 0u;
}

static void dpc_priv_cllc_reset_all(dpc_cllc_f32_t *cllc)
{
    dpc_priv_cllc_reset_loops(cllc);
    cllc->dwell_counter = 0u;
    cllc->dir_init      = 0u;
    cllc->active_dir    = DPC_CLLC_DIR_FORWARD;
}

/** @brief 初始化双向 CLLC 控制器（感性区下限、PFM/PSM 边界、双侧过压过流与换向消磁拍数）。
 *  @details 强制约束 freq_min >= inductive_floor、initial == freq_max、电压环 PI 输出在 [0, 1]
 *           区间且双侧母线/电流保护阈值严格有序；参数非法时自动清零实例。
 *  @param[out] cllc 双向 CLLC 实例指针（不可为 NULL）。
 *  @param[in]  cfg  配置结构体（含 PI、PFM、双侧电压/电流阈值、PSM 参数与换向消磁拍数）。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针或非有限值；DPC_ERR_RANGE 参数或边界越界。
 *  @note 初始化阶段调用，失败自动清零实例。
 */
dpc_status_t dpc_cllc_init_f32(dpc_cllc_f32_t *cllc, const dpc_cllc_cfg_f32_t *cfg)
{
    static const dpc_cllc_f32_t empty = {0};
    if (cllc == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *cllc = empty;
    if ((cfg == NULL) || !dpc_isfinite_f32(cfg->slew) || !dpc_isfinite_f32(cfg->v_pri_min) ||
        !dpc_isfinite_f32(cfg->v_pri_trip) || !dpc_isfinite_f32(cfg->v_sec_min) ||
        !dpc_isfinite_f32(cfg->v_sec_trip) || !dpc_isfinite_f32(cfg->i_pri_trip) ||
        !dpc_isfinite_f32(cfg->i_sec_trip) || !dpc_isfinite_f32(cfg->inductive_floor) ||
        !dpc_isfinite_f32(cfg->psm_split) || !dpc_isfinite_f32(cfg->psm_min) ||
        !dpc_isfinite_f32(cfg->sr_enable_load) || !dpc_isfinite_f32(cfg->sr_disable_load))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->slew <= 0.0f) || (cfg->slew > 1.0e6f) || (cfg->v_pri_min < 1.0e-3f) ||
        (cfg->v_pri_trip <= cfg->v_pri_min) || (cfg->v_pri_trip > 1.0e6f) || (cfg->v_sec_min < 1.0e-3f) ||
        (cfg->v_sec_trip <= cfg->v_sec_min) || (cfg->v_sec_trip > 1.0e6f) || (cfg->i_pri_trip <= 0.0f) ||
        (cfg->i_pri_trip > 1.0e6f) || (cfg->i_sec_trip <= 0.0f) || (cfg->i_sec_trip > 1.0e6f) ||
        (cfg->inductive_floor < 100.0f) || (cfg->frequency.freq_min < cfg->inductive_floor) ||
        (cfg->frequency.initial < cfg->frequency.freq_max) ||
        (cfg->frequency.initial > cfg->frequency.freq_max) ||
        (cfg->voltage.ts < cfg->frequency.ts) || (cfg->voltage.ts > cfg->frequency.ts) ||
        (cfg->voltage.out_min < 0.0f) || (cfg->voltage.out_min > 0.0f) || (cfg->voltage.out_max < 1.0f) ||
        (cfg->voltage.out_max > 1.0f) || (cfg->voltage.kp > 1.0e6f) || (cfg->voltage.ki > 1.0e6f) ||
        (cfg->psm_split < 0.0f) || (cfg->psm_split > 0.5f) || (cfg->psm_min < 0.05f) || (cfg->psm_min > 1.0f) ||
        (cfg->sr_enable_load < 0.0f) || (cfg->sr_enable_load > 1.0f) || (cfg->sr_disable_load < 0.0f) ||
        (cfg->sr_disable_load > cfg->sr_enable_load) || (cfg->reversal_dwell_ticks < 1u) ||
        (cfg->reversal_dwell_ticks > 100000u) ||
        (dpc_pfm_init_f32(&cllc->frequency, &cfg->frequency) != DPC_OK) ||
        (dpc_pi_init_f32(&cllc->voltage, &cfg->voltage) != DPC_OK) ||
        (dpc_softstart_init_f32(&cllc->start, cfg->slew, cfg->frequency.ts) != DPC_OK))
    {
        *cllc = empty;
        return DPC_ERR_RANGE;
    }

    cllc->v_pri_min            = cfg->v_pri_min;
    cllc->v_pri_trip           = cfg->v_pri_trip;
    cllc->v_sec_min            = cfg->v_sec_min;
    cllc->v_sec_trip           = cfg->v_sec_trip;
    cllc->i_pri_trip           = cfg->i_pri_trip;
    cllc->i_sec_trip           = cfg->i_sec_trip;
    cllc->psm_split            = cfg->psm_split;
    cllc->psm_min              = cfg->psm_min;
    cllc->sr_enable_load       = cfg->sr_enable_load;
    cllc->sr_disable_load      = cfg->sr_disable_load;
    cllc->reversal_dwell_ticks = cfg->reversal_dwell_ticks;
    dpc_priv_cllc_reset_all(cllc);
    cllc->ready = 1u;
    return DPC_OK;
}

static uint32_t dpc_priv_cllc_sample(const dpc_cllc_f32_t *cllc, const dpc_cllc_in_f32_t *in)
{
    if ((in->sample_valid != 1u) || (in->interlock_ok != 1u) || (in->direction > DPC_CLLC_DIR_REVERSE) ||
        !dpc_isfinite_f32(in->v_pri) || !dpc_isfinite_f32(in->v_sec) || !dpc_isfinite_f32(in->i_pri) ||
        !dpc_isfinite_f32(in->i_sec) || !dpc_isfinite_f32(in->reference) || !dpc_isfinite_f32(in->load_norm) ||
        (in->load_norm < 0.0f) || (in->load_norm > 1.0f))
    {
        return DPC_FAULT_INPUT;
    }
    if ((in->v_pri >= cllc->v_pri_trip) || (in->v_sec >= cllc->v_sec_trip))
    {
        return DPC_FAULT_OVERVOLTAGE;
    }
    if ((in->v_pri < cllc->v_pri_min) || (in->v_sec < cllc->v_sec_min))
    {
        return DPC_FAULT_BUS;
    }
    if ((in->i_pri >= cllc->i_pri_trip) || (in->i_pri <= -cllc->i_pri_trip) || (in->i_sec >= cllc->i_sec_trip) ||
        (in->i_sec <= -cllc->i_sec_trip))
    {
        return DPC_FAULT_OVERCURRENT;
    }
    if (in->direction == DPC_CLLC_DIR_FORWARD)
    {
        if ((in->reference < cllc->v_sec_min) || (in->reference >= cllc->v_sec_trip))
        {
            return DPC_FAULT_INPUT;
        }
    }
    else if ((in->reference < cllc->v_pri_min) || (in->reference >= cllc->v_pri_trip))
    {
        return DPC_FAULT_INPUT;
    }
    return 0u;
}

/** @brief 双向 CLLC 快环单拍执行（双侧保护 + 换向死区消磁 + PFM/PSM 混合调制 + 互斥 SR）。
 *  @details
 *    阶段 1：默认安全封波输出，检查句柄、使能合法性与双侧过压/欠压/过流；
 *    阶段 2：若运行中功率流方向发生翻转，立即置位消磁倒计时 dwell_counter，期间封锁双侧 PWM/SR
 *           并复位环路积分与开关频率至 freq_max；
 *    阶段 3：消磁结束后按当前方向以实测输出电压预偏置软启动，电压 PI 连续映射至 PSM/PFM，
 *           仅使能主动侧桥臂发波并按负载滞回门控被动侧同步整流（严禁双侧同时主动发波）。
 *  @param[in,out] cllc 已初始化的双向 CLLC 实例（单写者）。
 *  @param[in]     in   本拍双侧母线电压、谐振电流、目标电压、负载归一化值与功率流方向。
 *  @param[out]    out  完全覆写的频率、移相度、状态、原/副边 PWM 与 SR 使能及故障位。
 *  @note 快环 ISR 调用；双侧桥臂死区与硬件过流快断须由驱动电路/BSP 保证。
 */
void dpc_cllc_fast_step_f32(dpc_cllc_f32_t *cllc, const dpc_cllc_in_f32_t *in, dpc_cllc_out_f32_t *out)
{
    static const dpc_cllc_out_f32_t off = {0};
    if (out == NULL)
    {
        return;
    }
    *out = off;
    if ((cllc == NULL) || (cllc->ready == 0u))
    {
        out->faults = DPC_FAULT_INPUT;
        return;
    }
    if ((in == NULL) || (in->enable > 1u))
    {
        cllc->armed = 1u;
        dpc_fault_set(&cllc->fault, DPC_FAULT_INPUT);
        out->faults = cllc->fault.active;
        return;
    }
    if (in->enable == 0u)
    {
        dpc_priv_cllc_reset_all(cllc);
        cllc->armed = 0u;
        out->faults = cllc->fault.active;
        return;
    }

    cllc->armed = 1u;
    dpc_fault_set(&cllc->fault, dpc_priv_cllc_sample(cllc, in));
    if (cllc->fault.active != 0u)
    {
        out->faults = cllc->fault.active;
        return;
    }

    /* 首拍锁定方向；运行中方向翻转则进入消磁驻留封波窗口。 */
    if (cllc->dir_init == 0u)
    {
        cllc->active_dir        = in->direction;
        cllc->dir_init          = 1u;
        cllc->start.ramp.value  = (in->direction == DPC_CLLC_DIR_FORWARD) ? in->v_sec : in->v_pri;
    }
    else if (in->direction != cllc->active_dir)
    {
        cllc->active_dir    = in->direction;
        cllc->dwell_counter = cllc->reversal_dwell_ticks;
        dpc_priv_cllc_reset_loops(cllc);
    }

    if (cllc->dwell_counter > 0u)
    {
        --cllc->dwell_counter;
        out->state      = DPC_CLLC_STATE_DEAD_DWELL;
        out->active_dir = cllc->active_dir;
        out->frequency  = cllc->frequency.freq_max;
        if (cllc->dwell_counter == 0u)
        {
            cllc->start.ramp.value = (cllc->active_dir == DPC_CLLC_DIR_FORWARD) ? in->v_sec : in->v_pri;
        }
        out->faults = cllc->fault.active;
        return;
    }

    const dpc_f32_t v_fbk = (cllc->active_dir == DPC_CLLC_DIR_FORWARD) ? in->v_sec : in->v_pri;
    out->ramp_ref         = dpc_softstart_run_f32(&cllc->start, in->reference, 1u);

    const dpc_f32_t u = dpc_priv_cllc_clamp(dpc_pi_run_f32(&cllc->voltage, out->ramp_ref - v_fbk), 0.0f, 1.0f);
    dpc_f32_t       freq_req;
    dpc_f32_t       phase_cmd;
    if ((cllc->psm_split > 0.0f) && (u < cllc->psm_split))
    {
        freq_req  = cllc->frequency.freq_max;
        phase_cmd = cllc->psm_min + (u / cllc->psm_split) * (1.0f - cllc->psm_min);
    }
    else
    {
        const dpc_f32_t span  = 1.0f - cllc->psm_split;
        const dpc_f32_t ratio = (span > 0.0f) ? dpc_priv_cllc_clamp((u - cllc->psm_split) / span, 0.0f, 1.0f) : 0.0f;
        const dpc_f32_t fspan = cllc->frequency.freq_max - cllc->frequency.freq_min;
        freq_req              = cllc->frequency.freq_max - ratio * fspan;
        phase_cmd             = 1.0f;
    }

    out->frequency   = dpc_pfm_run_f32(&cllc->frequency, freq_req);
    out->phase_shift = dpc_priv_cllc_clamp(phase_cmd, cllc->psm_min, 1.0f);

    if (cllc->sr_active == 0u)
    {
        if (in->load_norm >= cllc->sr_enable_load)
        {
            cllc->sr_active = 1u;
        }
    }
    else if (in->load_norm <= cllc->sr_disable_load)
    {
        cllc->sr_active = 0u;
    }

    if (dpc_isfinite_f32(out->frequency) && dpc_isfinite_f32(out->phase_shift) && dpc_isfinite_f32(out->ramp_ref))
    {
        out->duty       = 0.5f;
        out->active_dir = cllc->active_dir;
        out->pwm_enable = 1u;
        if (cllc->active_dir == DPC_CLLC_DIR_FORWARD)
        {
            out->state         = DPC_CLLC_STATE_FORWARD;
            out->pri_pwm_en    = 1u;
            out->sec_sr_enable = cllc->sr_active;
        }
        else
        {
            out->state         = DPC_CLLC_STATE_REVERSE;
            out->sec_pwm_en    = 1u;
            out->pri_sr_enable = cllc->sr_active;
        }
    }
    else
    {
        *out = off;
        dpc_fault_set(&cllc->fault, DPC_FAULT_NUMERIC);
    }
    out->faults = cllc->fault.active;
}

/** @brief 停机确认（armed==0）后清除双向 CLLC 故障锁存并复位状态。
 *  @param[in,out] cllc 已初始化的双向 CLLC 实例。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_STATE 未初始化或未确认停机。
 *  @note 须先观测 enable==0 停机后再显式调用。
 */
dpc_status_t dpc_cllc_clear_f32(dpc_cllc_f32_t *cllc)
{
    if (cllc == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((cllc->ready == 0u) || (cllc->armed != 0u))
    {
        return DPC_ERR_STATE;
    }
    dpc_priv_cllc_reset_all(cllc);
    dpc_fault_clear(&cllc->fault, UINT32_MAX);
    return DPC_OK;
}
