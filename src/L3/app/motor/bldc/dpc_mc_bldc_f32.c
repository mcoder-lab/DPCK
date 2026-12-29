/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_mc_bldc_f32.c
 *  @brief 无刷直流电机（BLDC）六步方波驱动实现：霍尔换相与反电势过零（ZCD）30° 无感换相。
 *  @details
 *    支持两种换相策略与统一速度/母线电流双环：
 *      - 霍尔模式（HALL）：经 hall_map[8] 查表输出六管门控掩码，利用扇区沿周期估算转速与转向，
 *        仅在近零速允许翻转向以防高速反接制动；
 *      - 无感模式（SENSORLESS）：ALIGN 预定位 -> RAMP 开环强拖 -> CLOSED 闭环（每步换相后经
 *        demag_blank 拍消磁屏蔽，检测悬空相端电压相对虚拟中点 vn=(Va+Vb+Vc)/3 过零，延时 30° 换相）。
 */
#include "L3/app/motor/bldc/dpc_mc_bldc_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

/* ============================================================================
 * 1. 六步换相表、霍尔映射加载与内部辅助
 * ============================================================================ */

#define DPC_BLDC_PI_OVER_3_F32 1.0471975511965976f

static const uint32_t dpc_priv_bldc_gates[6] = {
    DPC_BLDC_GATE_AH | DPC_BLDC_GATE_BL, /* Step 0: A+ B- (C float, EMF falling) */
    DPC_BLDC_GATE_AH | DPC_BLDC_GATE_CL, /* Step 1: A+ C- (B float, EMF rising)  */
    DPC_BLDC_GATE_BH | DPC_BLDC_GATE_CL, /* Step 2: B+ C- (A float, EMF falling) */
    DPC_BLDC_GATE_BH | DPC_BLDC_GATE_AL, /* Step 3: B+ A- (C float, EMF rising)  */
    DPC_BLDC_GATE_CH | DPC_BLDC_GATE_AL, /* Step 4: C+ A- (B float, EMF falling) */
    DPC_BLDC_GATE_CH | DPC_BLDC_GATE_BL  /* Step 5: C+ B- (A float, EMF rising)  */
};

/* 默认 120° BLDC 六步霍尔序列映射：5->0, 1->1, 3->2, 2->3, 6->4, 4->5；0/7 非法返回 0xFF。
 * 注：若需与 dpc_hall_f32 默认表（1-5-4-6-2-3）或厂家接线对齐，可通过 cfg->hall_map[8] 自定义。
 */
static const uint_least8_t dpc_priv_hall_to_step[8] = {
    0xFFu, 1u, 3u, 2u, 5u, 0u, 4u, 0xFFu
};

static uint16_t dpc_priv_bl_load_hall_map(uint_least8_t dest[8], const uint_least8_t src[8])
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
            dest[i] = dpc_priv_hall_to_step[i];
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
    dest[0] = 0xFFu;
    dest[7] = 0xFFu;
    for (uint32_t code = 1u; code <= 6u; ++code)
    {
        dest[code] = src[code];
    }
    return 1u;
}

static dpc_f32_t dpc_priv_bl_clamp(dpc_f32_t val, dpc_f32_t lo, dpc_f32_t hi)
{
    if (val < lo)
    {
        return lo;
    }
    if (val > hi)
    {
        return hi;
    }
    return val;
}

static dpc_f32_t dpc_priv_bl_abs(dpc_f32_t x)
{
    return (x < 0.0f) ? -x : x;
}

static uint32_t dpc_priv_bl_cfg_finite(const dpc_mc_bldc_cfg_f32_t *cfg)
{
    return (uint32_t)(dpc_isfinite_f32(cfg->ts) && dpc_isfinite_f32(cfg->align_duty) &&
                      dpc_isfinite_f32(cfg->ramp_duty) && dpc_isfinite_f32(cfg->omega_e_start) &&
                      dpc_isfinite_f32(cfg->omega_e_handover) && dpc_isfinite_f32(cfg->ramp_accel) &&
                      dpc_isfinite_f32(cfg->zcd_hyst_v) && dpc_isfinite_f32(cfg->speed_slew) &&
                      dpc_isfinite_f32(cfg->speed_limit) && dpc_isfinite_f32(cfg->i_limit) &&
                      dpc_isfinite_f32(cfg->i_trip) && dpc_isfinite_f32(cfg->bus_min) &&
                      dpc_isfinite_f32(cfg->bus_max) && dpc_isfinite_f32(cfg->duty_min) &&
                      dpc_isfinite_f32(cfg->duty_max));
}

static void dpc_priv_bl_reset(dpc_mc_bldc_f32_t *bldc)
{
    dpc_pi_reset_f32(&bldc->speed_pi, 0.0f);
    dpc_pi_reset_f32(&bldc->current_pi, 0.0f);
    dpc_ramp_reset_f32(&bldc->speed_ramp, 0.0f);
    bldc->omega_e_est    = 0.0f;
    bldc->ramp_angle     = 0.0f;
    bldc->step_period_f  = 200.0f;
    bldc->state          = DPC_BLDC_STATE_STOP;
    bldc->step           = 0u;
    bldc->prev_hall      = 0u;
    bldc->ticks_in_step  = 0u;
    bldc->zcd_found      = 0u;
    bldc->comm_countdown = 0u;
    bldc->direction      = 1;
}

/**
 * @brief 初始化 BLDC 六步方波控制器。
 * @details 校验霍尔/无感起动参数、消磁屏蔽与过零超时，初始化速度/电流双环 PI、
 *          速度斜坡并加载自定义或默认霍尔扇区映射表。
 * @param[out] bldc BLDC 控制实例指针。
 * @param[in]  cfg  配置结构体指针。
 * @return DPC_OK 成功；DPC_ERR_PARAM 参数为空或含非有限数；DPC_ERR_RANGE 参数越界。
 */
dpc_status_t dpc_mc_bldc_init_f32(dpc_mc_bldc_f32_t *bldc, const dpc_mc_bldc_cfg_f32_t *cfg)
{
    static const dpc_mc_bldc_f32_t empty = {0};
    if (bldc == NULL)
    {
        return DPC_ERR_PARAM;
    }
    *bldc = empty;
    if ((cfg == NULL) || !dpc_priv_bl_cfg_finite(cfg))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->ts < 1.0e-6f) || (cfg->ts > 1.0e-3f) || (cfg->mode > DPC_BLDC_MODE_SENSORLESS) ||
        (cfg->pole_pairs < 1u) || (cfg->pole_pairs > 128u) || (cfg->align_duty <= 0.0f) || (cfg->align_duty > 0.5f) ||
        (cfg->align_ticks < 10u) || (cfg->align_ticks > 50000u) || (cfg->ramp_duty <= 0.0f) ||
        (cfg->ramp_duty > 0.8f) || (cfg->omega_e_start <= 0.0f) || (cfg->omega_e_handover <= cfg->omega_e_start) ||
        (cfg->omega_e_handover > 1.0e5f) || (cfg->ramp_accel <= 0.0f) || (cfg->ramp_accel > 1.0e6f) ||
        (cfg->zcd_hyst_v < 0.0f) || (cfg->demag_blank_ticks < 1u) || (cfg->demag_blank_ticks > 500u) ||
        (cfg->zcd_timeout_ticks < 20u) || (cfg->zcd_timeout_ticks > 200000u) || (cfg->speed_slew <= 0.0f) ||
        (cfg->speed_slew > 1.0e6f) || (cfg->speed_limit <= 0.0f) || (cfg->speed_limit > 1.0e5f) ||
        (cfg->i_limit <= 0.0f) || (cfg->i_trip <= cfg->i_limit) || (cfg->i_trip > 1.0e4f) || (cfg->bus_min <= 0.0f) ||
        (cfg->bus_max <= cfg->bus_min) || (cfg->bus_max > 3000.0f) || (cfg->duty_min < 0.0f) ||
        (cfg->duty_min > 0.2f) || (cfg->duty_max < 0.2f) || (cfg->duty_max > 0.98f) ||
        (cfg->duty_max <= cfg->duty_min) || (cfg->speed_pi.ts < cfg->ts) || (cfg->speed_pi.ts > cfg->ts) ||
        (cfg->current_pi.ts < cfg->ts) || (cfg->current_pi.ts > cfg->ts) || (cfg->speed_pi.kp > 1.0e6f) ||
        (cfg->speed_pi.ki > 1.0e6f) || (cfg->current_pi.kp > 1.0e6f) || (cfg->current_pi.ki > 1.0e6f) ||
        (dpc_pi_init_f32(&bldc->speed_pi, &cfg->speed_pi) != DPC_OK) ||
        (dpc_pi_init_f32(&bldc->current_pi, &cfg->current_pi) != DPC_OK) ||
        (dpc_ramp_init_f32(&bldc->speed_ramp, cfg->speed_slew, cfg->speed_slew, cfg->ts) != DPC_OK))
    {
        *bldc = empty;
        return DPC_ERR_RANGE;
    }

    bldc->ts               = cfg->ts;
    bldc->align_duty       = cfg->align_duty;
    bldc->ramp_duty        = cfg->ramp_duty;
    bldc->omega_e_start    = cfg->omega_e_start;
    bldc->omega_e_handover = cfg->omega_e_handover;
    bldc->ramp_accel       = cfg->ramp_accel;
    bldc->zcd_hyst_v       = cfg->zcd_hyst_v;
    bldc->speed_limit      = cfg->speed_limit;
    bldc->i_limit          = cfg->i_limit;
    bldc->i_trip           = cfg->i_trip;
    bldc->bus_min          = cfg->bus_min;
    bldc->bus_max          = cfg->bus_max;
    bldc->duty_min         = cfg->duty_min;
    bldc->duty_max         = cfg->duty_max;
    bldc->mode             = cfg->mode;
    bldc->pole_pairs       = cfg->pole_pairs;
    bldc->align_ticks      = cfg->align_ticks;
    bldc->demag_blank      = cfg->demag_blank_ticks;
    bldc->zcd_timeout      = cfg->zcd_timeout_ticks;
    if (dpc_priv_bl_load_hall_map(bldc->hall_map, cfg->hall_map) == 0u)
    {
        *bldc = empty;
        return DPC_ERR_RANGE;
    }
    dpc_priv_bl_reset(bldc);
    bldc->ready = 1u;
    return DPC_OK;
}

/* ============================================================================
 * 2. 保护检测、霍尔/反电势过零六步换相步进与故障清除
 * ============================================================================ */

static uint32_t dpc_priv_bl_check(const dpc_mc_bldc_f32_t *bldc, const dpc_mc_bldc_in_f32_t *in)
{
    if ((in->sample_valid != 1u) || (in->interlock_ok != 1u) || !dpc_isfinite_f32(in->v_phase.a) ||
        !dpc_isfinite_f32(in->v_phase.b) || !dpc_isfinite_f32(in->v_phase.c) || !dpc_isfinite_f32(in->i_bus) ||
        !dpc_isfinite_f32(in->vdc) || !dpc_isfinite_f32(in->omega_m_ref))
    {
        return DPC_FAULT_INPUT;
    }
    if ((in->vdc < bldc->bus_min) || (in->vdc >= bldc->bus_max))
    {
        return (in->vdc >= bldc->bus_max) ? DPC_FAULT_OVERVOLTAGE : DPC_FAULT_BUS;
    }
    const dpc_f32_t vp_limit = 2.0f * bldc->bus_max;
    if ((dpc_priv_bl_abs(in->v_phase.a) > vp_limit) || (dpc_priv_bl_abs(in->v_phase.b) > vp_limit) ||
        (dpc_priv_bl_abs(in->v_phase.c) > vp_limit))
    {
        return DPC_FAULT_OVERVOLTAGE;
    }
    if (dpc_priv_bl_abs(in->i_bus) >= bldc->i_trip)
    {
        return DPC_FAULT_OVERCURRENT;
    }
    return 0u;
}

static dpc_f32_t dpc_priv_bl_float_v(uint32_t step, const dpc_abc_f32_t *vp)
{
    const dpc_f32_t vn = (vp->a + vp->b + vp->c) * (1.0f / 3.0f);
    if ((step == 0u) || (step == 3u))
    {
        return vp->c - vn;
    }
    if ((step == 1u) || (step == 4u))
    {
        return vp->b - vn;
    }
    return vp->a - vn;
}

static dpc_f32_t dpc_priv_bl_closed_duty(dpc_mc_bldc_f32_t *bldc, dpc_f32_t omega_m_ref_abs, dpc_f32_t omega_m_abs,
                                         dpc_f32_t i_bus, dpc_f32_t *i_ref_out)
{
    const dpc_f32_t w_cmd =
        dpc_ramp_run_f32(&bldc->speed_ramp, dpc_priv_bl_clamp(omega_m_ref_abs, 0.0f, bldc->speed_limit));
    const dpc_f32_t err_w = w_cmd - omega_m_abs;
    const dpc_f32_t old_w = bldc->speed_pi.integ;
    dpc_f32_t       i_ref = dpc_pi_run_f32(&bldc->speed_pi, err_w);
    if ((i_ref > bldc->i_limit) && (err_w > 0.0f))
    {
        bldc->speed_pi.integ = old_w;
        i_ref                = bldc->i_limit;
    }
    else if ((i_ref < 0.0f) && (err_w < 0.0f))
    {
        bldc->speed_pi.integ = old_w;
        i_ref                = 0.0f;
    }
    else
    {
        i_ref = dpc_priv_bl_clamp(i_ref, 0.0f, bldc->i_limit);
    }
    *i_ref_out = i_ref;

    const dpc_f32_t err_i = i_ref - i_bus;
    const dpc_f32_t old_i = bldc->current_pi.integ;
    dpc_f32_t       duty  = dpc_pi_run_f32(&bldc->current_pi, err_i);
    if ((duty > bldc->duty_max) && (err_i > 0.0f))
    {
        bldc->current_pi.integ = old_i;
        duty                   = bldc->duty_max;
    }
    else if ((duty < bldc->duty_min) && (err_i < 0.0f))
    {
        bldc->current_pi.integ = old_i;
        duty                   = bldc->duty_min;
    }
    else
    {
        duty = dpc_priv_bl_clamp(duty, bldc->duty_min, bldc->duty_max);
    }
    return duty;
}

/**
 * @brief BLDC 六步方波高频控制步进（PWM ISR 主入口）。
 * @details 完成母线/过流保护检测，霍尔模式执行防高速反转六步查表换相，
 *          无感模式执行 ALIGN -> RAMP -> CLOSED 反电势过零 30° 延时换相，
 *          串联速度/母线电流双环输出六管门控掩码 gate_mask 与 PWM 占空比。
 * @param[in,out] bldc BLDC 控制实例指针。
 * @param[in]     in   当拍采样与速度指令输入指针。
 * @param[out]    out  当拍占空比、门控掩码、换相步与故障字输出指针。
 */
void dpc_mc_bldc_fast_step_f32(dpc_mc_bldc_f32_t *bldc, const dpc_mc_bldc_in_f32_t *in, dpc_mc_bldc_out_f32_t *out)
{
    static const dpc_mc_bldc_out_f32_t off = {0};
    if (out == NULL)
    {
        return;
    }
    *out = off;
    if ((bldc == NULL) || (bldc->ready == 0u))
    {
        out->state  = DPC_BLDC_STATE_STOP;
        out->faults = DPC_FAULT_INPUT;
        return;
    }
    if ((in == NULL) || (in->enable > 1u))
    {
        bldc->armed = 1u;
        dpc_fault_set(&bldc->fault, DPC_FAULT_INPUT);
        out->faults = bldc->fault.active;
        return;
    }
    if (in->enable == 0u)
    {
        dpc_priv_bl_reset(bldc);
        bldc->armed = 0u;
        out->state  = DPC_BLDC_STATE_STOP;
        out->faults = bldc->fault.active;
        return;
    }

    bldc->armed = 1u;
    dpc_fault_set(&bldc->fault, dpc_priv_bl_check(bldc, in));
    if (bldc->fault.active != 0u)
    {
        out->faults = bldc->fault.active;
        return;
    }

    dpc_f32_t duty  = 0.0f;
    dpc_f32_t i_ref = 0.0f;

    if (bldc->mode == DPC_BLDC_MODE_HALL)
    {
        /* 1. 霍尔有感六步换相：检验有效 3 位霍尔码，支持正反转与自定义 hall_map。 */
        if ((in->hall_code > 7u) || (bldc->hall_map[in->hall_code] == 0xFFu))
        {
            dpc_fault_set(&bldc->fault, DPC_FAULT_ENCODER);
            *out        = off;
            out->faults = bldc->fault.active;
            return;
        }
        bldc->state             = DPC_BLDC_STATE_CLOSED;
        const uint32_t raw_step = (uint32_t)bldc->hall_map[in->hall_code];
        const int32_t  cmd_dir  = (in->omega_m_ref < 0.0f) ? -1 : 1;
        ++bldc->ticks_in_step;
        if ((bldc->prev_hall != 0u) && (in->hall_code != bldc->prev_hall))
        {
            /* 按霍尔扇区真实跳变顺序推断转向与转速符号，不盲目绑定指令符号。 */
            const uint32_t prev_step = (uint32_t)bldc->hall_map[bldc->prev_hall];
            const uint32_t delta     = (raw_step + 6u - prev_step) % 6u;
            int32_t        meas_dir  = bldc->direction;
            if ((delta == 1u) || (delta == 2u))
            {
                meas_dir = 1;
            }
            else if ((delta == 4u) || (delta == 5u))
            {
                meas_dir = -1;
            }
            const dpc_f32_t p_new = (dpc_f32_t)bldc->ticks_in_step;
            bldc->step_period_f   = 0.5f * bldc->step_period_f + 0.5f * p_new;
            bldc->omega_e_est =
                (dpc_f32_t)meas_dir * (DPC_BLDC_PI_OVER_3_F32 / (bldc->step_period_f * bldc->ts));
            bldc->ticks_in_step = 0u;
        }
        else if (bldc->ticks_in_step >= bldc->zcd_timeout)
        {
            bldc->omega_e_est = 0.0f;
        }
        /* 仅在静止/近零速时允许翻转六步换相方向；高速收到反向指令先减速至零，防止瞬间反接制动。 */
        const dpc_f32_t w_e_abs = dpc_priv_bl_abs(bldc->omega_e_est);
        if ((bldc->prev_hall == 0u) || (w_e_abs <= bldc->omega_e_start))
        {
            bldc->direction = cmd_dir;
        }
        bldc->step      = (bldc->direction >= 0) ? raw_step : ((raw_step + 3u) % 6u);
        bldc->prev_hall = in->hall_code;

        const dpc_f32_t w_m_abs = w_e_abs / (dpc_f32_t)bldc->pole_pairs;
        const dpc_f32_t w_ref_abs =
            (cmd_dir == bldc->direction) ? dpc_priv_bl_abs(in->omega_m_ref) : 0.0f;
        duty = dpc_priv_bl_closed_duty(bldc, w_ref_abs, w_m_abs, in->i_bus, &i_ref);
    }
    else
    {
        /* 2. 反电势过零（ZCD）无感三段式：ALIGN -> RAMP -> CLOSED。 */
        bldc->direction = 1;
        if (bldc->state == DPC_BLDC_STATE_STOP)
        {
            bldc->state         = DPC_BLDC_STATE_ALIGN;
            bldc->step          = 0u;
            bldc->ticks_in_step = 0u;
            bldc->omega_e_est   = 0.0f;
        }

        if (bldc->state == DPC_BLDC_STATE_ALIGN)
        {
            duty = bldc->align_duty;
            ++bldc->ticks_in_step;
            if (bldc->ticks_in_step >= bldc->align_ticks)
            {
                bldc->state         = DPC_BLDC_STATE_RAMP;
                bldc->ticks_in_step = 0u;
                bldc->omega_e_est   = bldc->omega_e_start;
                bldc->ramp_angle    = 0.0f;
            }
        }
        else if (bldc->state == DPC_BLDC_STATE_RAMP)
        {
            duty = bldc->ramp_duty;
            bldc->omega_e_est += bldc->ramp_accel * bldc->ts;
            bldc->ramp_angle += bldc->omega_e_est * bldc->ts;
            ++bldc->ticks_in_step;
            if (bldc->ramp_angle >= DPC_BLDC_PI_OVER_3_F32)
            {
                uint32_t wraps = 0u;
                while ((bldc->ramp_angle >= DPC_BLDC_PI_OVER_3_F32) && (wraps < 6u))
                {
                    bldc->ramp_angle -= DPC_BLDC_PI_OVER_3_F32;
                    bldc->step = (bldc->step + 1u) % 6u;
                    ++wraps;
                }
                if (bldc->ramp_angle >= DPC_BLDC_PI_OVER_3_F32)
                {
                    bldc->ramp_angle = 0.0f;
                }
                bldc->ticks_in_step = 0u;
                if (bldc->omega_e_est >= bldc->omega_e_handover)
                {
                    bldc->step_period_f  = DPC_BLDC_PI_OVER_3_F32 / (bldc->omega_e_est * bldc->ts);
                    bldc->zcd_found      = 0u;
                    bldc->comm_countdown = 0u;
                    dpc_ramp_reset_f32(&bldc->speed_ramp, bldc->omega_e_est / (dpc_f32_t)bldc->pole_pairs);
                    dpc_pi_reset_f32(&bldc->current_pi, bldc->ramp_duty);
                    bldc->state = DPC_BLDC_STATE_CLOSED;
                }
            }
        }
        else
        {
            /* CLOSED 阶段：消磁屏蔽后监测悬空相反电势过零，延时 30°（step_period/2）换相。 */
            ++bldc->ticks_in_step;
            if (bldc->ticks_in_step >= bldc->zcd_timeout)
            {
                dpc_fault_set(&bldc->fault, DPC_FAULT_ESTIMATOR);
                *out        = off;
                out->faults = bldc->fault.active;
                return;
            }

            if ((bldc->zcd_found == 0u) && (bldc->ticks_in_step >= bldc->demag_blank))
            {
                const dpc_f32_t vf     = dpc_priv_bl_float_v(bldc->step, &in->v_phase);
                const uint32_t  rising = bldc->step & 1u;
                if (((rising != 0u) && (vf >= bldc->zcd_hyst_v)) ||
                    ((rising == 0u) && (vf <= -bldc->zcd_hyst_v)))
                {
                    bldc->zcd_found      = 1u;
                    uint32_t half_period = (uint32_t)(0.5f * bldc->step_period_f + 0.5f);
                    if (half_period < 1u)
                    {
                        half_period = 1u;
                    }
                    bldc->comm_countdown = half_period;
                }
            }
            else if (bldc->zcd_found != 0u)
            {
                if (bldc->comm_countdown > 1u)
                {
                    --bldc->comm_countdown;
                }
                else
                {
                    const dpc_f32_t p_new = (dpc_f32_t)bldc->ticks_in_step;
                    bldc->step_period_f   = 0.7f * bldc->step_period_f + 0.3f * p_new;
                    if (bldc->step_period_f < 2.0f)
                    {
                        bldc->step_period_f = 2.0f;
                    }
                    bldc->omega_e_est    = DPC_BLDC_PI_OVER_3_F32 / (bldc->step_period_f * bldc->ts);
                    bldc->step           = (bldc->step + 1u) % 6u;
                    bldc->ticks_in_step  = 0u;
                    bldc->zcd_found      = 0u;
                    bldc->comm_countdown = 0u;
                }
            }

            const dpc_f32_t w_m_abs = bldc->omega_e_est / (dpc_f32_t)bldc->pole_pairs;
            const dpc_f32_t w_req   = (in->omega_m_ref > 0.0f) ? in->omega_m_ref : 0.0f;
            duty                    = dpc_priv_bl_closed_duty(bldc, w_req, w_m_abs, in->i_bus, &i_ref);
        }
    }

    const dpc_f32_t w_m = bldc->omega_e_est / (dpc_f32_t)bldc->pole_pairs;
    if (!dpc_isfinite_f32(duty) || !dpc_isfinite_f32(w_m))
    {
        dpc_fault_set(&bldc->fault, DPC_FAULT_NUMERIC);
        *out        = off;
        out->faults = bldc->fault.active;
        return;
    }

    out->duty         = duty;
    out->i_bus_ref    = i_ref;
    out->omega_e      = bldc->omega_e_est;
    out->omega_m      = w_m;
    out->step         = bldc->step;
    out->gate_mask    = dpc_priv_bldc_gates[bldc->step];
    out->zcd_detected = bldc->zcd_found;
    out->state        = bldc->state;
    out->pwm_enable   = 1u;
    out->faults       = 0u;
}

/**
 * @brief 清除 BLDC 控制器故障锁存并复位内部状态。
 * @details 安全联锁：要求快环已观测到 enable == 0（armed == 0）后方可清故障。
 * @param[in,out] bldc BLDC 控制实例指针。
 * @return DPC_OK 成功；DPC_ERR_PARAM 指针为空；DPC_ERR_STATE 未就绪或仍在使能态。
 */
dpc_status_t dpc_mc_bldc_clear_f32(dpc_mc_bldc_f32_t *bldc)
{
    if (bldc == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((bldc->ready == 0u) || (bldc->armed != 0u))
    {
        return DPC_ERR_STATE;
    }
    dpc_priv_bl_reset(bldc);
    dpc_fault_clear(&bldc->fault, UINT32_MAX);
    return DPC_OK;
}
