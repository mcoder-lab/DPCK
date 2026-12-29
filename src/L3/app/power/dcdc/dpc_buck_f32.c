/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_buck_f32.c
 *  @brief 同步 Buck 变换器闭环控制器实现（支持电压型 2P2Z 与峰值/平均电流型双闭环 PI）。
 *  @details
 *    控制框图：
 *      - 电压模式：v_ref(预偏置软启动) - vout -> 2P2Z 补偿器 -> duty；
 *      - 电流模式：v_ref(预偏置软启动) - vout -> 外环电压 PI -> i_ref -> 内环电流 PI -> duty。
 *    保护契约：输入欠/过压（BUS）、输出过压（OVERVOLTAGE）、电感过流（OVERCURRENT）、
 *    非有限数与非法使能均立即锁存故障并封波，须显式观测 enable==0 后才允许 clear_f32。
 */
#include "L3/app/power/dcdc/dpc_buck_f32.h"
#include "L0/core/dpc_finite.h"

/* 内部辅助：校验输入/输出电压与过流门限有限性及合理区间。 */
static uint16_t dpc_priv_buck_limits(const dpc_buck_cfg_f32_t *cfg)
{
    return (uint16_t)(dpc_isfinite_f32(cfg->v_in_min) && dpc_isfinite_f32(cfg->v_in_max) &&
                      (cfg->v_in_min >= 1.0e-3f) && (cfg->v_in_max > cfg->v_in_min) && (cfg->v_in_max <= 1.0e6f) &&
                      dpc_isfinite_f32(cfg->v_out_trip) && (cfg->v_out_trip > 0.0f) && (cfg->v_out_trip <= 1.0e6f) &&
                      dpc_isfinite_f32(cfg->current_trip) && (cfg->current_trip > 0.0f) &&
                      (cfg->current_trip <= 1.0e6f));
}

/* 内部辅助：校核 PI 采样周期与外环/内环单向限幅及增益上界。 */
static uint16_t dpc_priv_buck_pi_range(const dpc_pi_cfg_f32_t *cfg, dpc_f32_t ts, dpc_f32_t limit)
{
    /* 两个方向比较用于精确验证周期一致性，保持 -Wfloat-equal。 */
    return (uint16_t)((cfg->ts >= ts) && (cfg->ts <= ts) && (cfg->out_min >= 0.0f) && (cfg->out_min <= 0.0f) &&
                      (cfg->out_max <= limit) && (cfg->kp <= 1.0e6f) && (cfg->ki <= 1.0e6f));
}

/* 内部辅助：按电压型 2P2Z 或电流型双环 PI 分别初始化控制内核。 */
static dpc_status_t dpc_priv_buck_mode(dpc_buck_f32_t *buck, const dpc_buck_cfg_f32_t *cfg)
{
    if (cfg->mode == DPC_BUCK_VOLTAGE_MODE)
    {
        if ((dpc_2p2z_init_f32(&buck->voltage, &cfg->voltage) != DPC_OK) || (cfg->voltage.out_min < 0.0f) ||
            (cfg->voltage.out_min > 0.0f) || (cfg->voltage.out_max > 1.0f))
        {
            return DPC_ERR_RANGE;
        }
    }
    else if (cfg->mode == DPC_BUCK_CURRENT_MODE)
    {
        if ((dpc_pi_init_f32(&buck->outer, &cfg->outer) != DPC_OK) ||
            (dpc_pi_init_f32(&buck->inner, &cfg->inner) != DPC_OK) ||
            !dpc_priv_buck_pi_range(&cfg->outer, cfg->ts, cfg->current_trip) ||
            !dpc_priv_buck_pi_range(&cfg->inner, cfg->ts, 1.0f))
        {
            return DPC_ERR_RANGE;
        }
    }
    else
    {
        return DPC_ERR_PARAM;
    }
    return DPC_OK;
}

/** @brief 初始化同步 Buck 变换器控制内核、软启动与保护阈值。
 *  @details 校验采样周期、母线/输出过压与过流门限及所选模式控制器参数；失败自动清零实例。
 *  @param[out] buck 控制器实例指针（不可为 NULL）。
 *  @param[in]  cfg  配置参数（支持电压型 2P2Z 与电流型双环 PI）。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针或非法模式；DPC_ERR_RANGE 参数越界。
 *  @note 初始化阶段调用；不得在运行态直接覆写未停机实例。
 */
dpc_status_t dpc_buck_init_f32(dpc_buck_f32_t *buck, const dpc_buck_cfg_f32_t *cfg)
{
    if (buck == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_buck_f32_t empty = {0};
    *buck                             = empty;
    if ((cfg == NULL) || !dpc_isfinite_f32(cfg->ts))
    {
        return DPC_ERR_PARAM;
    }
    if (!dpc_priv_buck_limits(cfg) || (cfg->ts < 1.0e-6f) || (cfg->ts > 1.0f) ||
        (dpc_softstart_init_f32(&buck->start, cfg->slew, cfg->ts) != DPC_OK))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_status_t status = dpc_priv_buck_mode(buck, cfg);
    if (status != DPC_OK)
    {
        *buck = empty;
        return status;
    }
    buck->v_in_min     = cfg->v_in_min;
    buck->v_in_max     = cfg->v_in_max;
    buck->v_out_trip   = cfg->v_out_trip;
    buck->current_trip = cfg->current_trip;
    buck->mode         = cfg->mode;
    buck->ready        = 1u;
    return DPC_OK;
}

/* 内部辅助：清零软启动斜坡与电压/电流环内部历史状态。 */
static void dpc_priv_buck_reset(dpc_buck_f32_t *buck)
{
    (void)dpc_softstart_run_f32(&buck->start, 0.0f, 0u);
    if (buck->mode == DPC_BUCK_VOLTAGE_MODE)
    {
        buck->voltage.state[0] = 0.0f;
        buck->voltage.state[1] = 0.0f;
    }
    else
    {
        dpc_pi_reset_f32(&buck->outer, 0.0f);
        dpc_pi_reset_f32(&buck->inner, 0.0f);
    }
}

/* 内部辅助：执行单拍采样有效性、输入母线窗口、输出过压与电感过流检查。 */
static uint32_t dpc_priv_buck_sample(const dpc_buck_f32_t *buck, const dpc_buck_in_f32_t *in)
{
    if ((in->sample_valid != 1u) || !dpc_isfinite_f32(in->vin) || !dpc_isfinite_f32(in->vout) ||
        !dpc_isfinite_f32(in->il) || !dpc_isfinite_f32(in->reference))
    {
        return DPC_FAULT_INPUT;
    }
    if ((in->vin < buck->v_in_min) || (in->vin > buck->v_in_max))
    {
        return DPC_FAULT_BUS;
    }
    if (in->vout >= buck->v_out_trip)
    {
        return DPC_FAULT_OVERVOLTAGE;
    }
    if ((in->il >= buck->current_trip) || (in->il <= -buck->current_trip))
    {
        return DPC_FAULT_OVERCURRENT;
    }
    if ((in->reference < 0.0f) || (in->reference >= buck->v_out_trip) || (in->vout < -0.1f))
    {
        return DPC_FAULT_INPUT;
    }
    return 0u;
}

/* 内部辅助：执行软启动参考斜坡及电压型 2P2Z 或电流型双环 PI 计算。 */
static void dpc_priv_buck_run(dpc_buck_f32_t *buck, const dpc_buck_in_f32_t *in, dpc_buck_out_f32_t *out)
{
    out->ramp_ref         = dpc_softstart_run_f32(&buck->start, in->reference, 1u);
    const dpc_f32_t error = out->ramp_ref - in->vout;
    if (buck->mode == DPC_BUCK_VOLTAGE_MODE)
    {
        out->duty = dpc_2p2z_run_f32(&buck->voltage, error);
    }
    else
    {
        out->current_ref = dpc_pi_run_f32(&buck->outer, error);
        out->duty        = dpc_pi_run_f32(&buck->inner, out->current_ref - in->il);
    }
}

/** @brief 同步 Buck 快环单拍执行（含预偏置软启、双模式闭环、数值与硬件保护锁存）。
 *  @details
 *    阶段 1：先以安全封波态覆写 *out；校验实例就绪与输入/使能合法性（非法保持 armed=1）；
 *    阶段 2：enable==0 复位内部状态并清 armed=0 确认停机；enable==1 执行采样与越限故障锁存；
 *    阶段 3：首次使能上升沿以 clamp(vout, 0, reference) 播种软启动，防止预充电容反向倒灌；
 *    阶段 4：执行闭环计算并校验占空比有限性，合法时置 pwm_enable=1，否则锁存 DPC_FAULT_NUMERIC。
 *  @param[in,out] buck 已初始化的 Buck 实例（单写者）。
 *  @param[in]     in   本拍 Vin/Vout/IL [V/A]、电压给定、采样有效与使能信号。
 *  @param[out]    out  完全覆写的占空比、参考电流、PWM 许可与锁存故障掩码。
 *  @note 在主 PWM 快环 ISR 内每拍调用；硬件直通/死区/逐周期限流仍须由 BSP 独立保障。
 */
void dpc_buck_fast_step_f32(dpc_buck_f32_t *buck, const dpc_buck_in_f32_t *in, dpc_buck_out_f32_t *out)
{
    if (out == NULL)
    {
        return;
    }
    static const dpc_buck_out_f32_t off = {0};
    *out                                = off;
    if ((buck == NULL) || (buck->ready == 0u))
    {
        out->faults = DPC_FAULT_INPUT;
        return;
    }
    if ((in == NULL) || (in->enable > 1u))
    {
        /* 输入缺失或使能非法时必须保持 armed=1，要求显式观测到 enable==0 后才允许清故障。 */
        buck->armed = 1u;
        dpc_fault_set(&buck->fault, DPC_FAULT_INPUT);
        dpc_priv_buck_reset(buck);
    }
    else if (in->enable == 0u)
    {
        dpc_priv_buck_reset(buck);
        buck->armed = 0u;
    }
    else
    {
        const uint32_t was_armed = buck->armed;
        buck->armed              = 1u;
        dpc_fault_set(&buck->fault, dpc_priv_buck_sample(buck, in));
        if (buck->fault.active == 0u)
        {
            if (was_armed == 0u)
            {
                /* 预偏置软启动：以实测 vout 钳位至 [0, reference] 播种斜坡起点，避免预充电容反向倒灌。 */
                dpc_f32_t seed = (in->vout > 0.0f) ? in->vout : 0.0f;
                if (seed > in->reference)
                {
                    seed = in->reference;
                }
                dpc_softstart_reset_f32(&buck->start, seed);
            }
            dpc_priv_buck_run(buck, in, out);
            if (dpc_isfinite_f32(out->duty))
            {
                out->pwm_enable = 1u;
            }
            else
            {
                *out = off;
                dpc_fault_set(&buck->fault, DPC_FAULT_NUMERIC);
            }
        }
    }
    out->faults = buck->fault.active;
}

/** @brief 在确认停机（armed==0）后清除 Buck 故障锁存并复位控制状态。
 *  @param[in,out] buck 已初始化的 Buck 实例。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_STATE 未初始化或未观测到 enable==0 停机。
 *  @note 外部安全管理确认硬件故障消除后调用。
 */
dpc_status_t dpc_buck_clear_f32(dpc_buck_f32_t *buck)
{
    if (buck == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((buck->ready == 0u) || (buck->armed != 0u))
    {
        return DPC_ERR_STATE;
    }
    dpc_priv_buck_reset(buck);
    dpc_fault_clear(&buck->fault, UINT32_MAX);
    return DPC_OK;
}
