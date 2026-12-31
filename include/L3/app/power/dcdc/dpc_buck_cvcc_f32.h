/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file    dpc_buck_cvcc_f32.h
 * @brief   多相交错并联 CV/CC 可编程同步 Buck 直流源（双外环迟滞仲裁、跟踪抗饱和与预偏置防倒灌，支持 CLA1）。
 *
 * @details
 *   控制架构：
 *     1. 双外环并行与主模式优先仲裁：恒压外环 PI（outer_v）与恒流外环 PI（outer_i）均输出总电感电流参考；
 *        未启用优先迟滞（enter_samples == 0）时采用经典最小值选择 min(i_cv, i_cc)；启用优先迟滞后，
 *        靠近副环边界按连续拍数确认平滑切入，原始采样明显越限时（LIMIT_FAST）当拍立即接管；
 *     2. 反向跟踪抗饱和：每拍将未选中（或被钳位）外环的积分项反算为 i_tot - Kp * err，确保 CV <-> CC
 *        模式切换瞬间控制量 C0 连续、零退饱和滞后超调；
 *     3. 实测预偏置软启动：使能上升沿以实测 vout/iout 播种斜坡与内环初始占空比 vout/vin，可选三次
 *        S 曲线（3u^2 - 2u^3）无除法平滑轨迹，彻底杜绝预充电容或外接电池场景下同步下管吸流倒灌。
 *
 * @copyright Copyright (c) 2026 DPCK contributors
 */
#ifndef DPC_BUCK_CVCC_F32_H
#define DPC_BUCK_CVCC_F32_H

#include "L0/core/dpc_assert.h"
#include "L0/core/dpc_finite.h"
#include "L1/math/dpc_basic_f32.h"
#include "L2/ctrl/controller/dpc_pi_f32.h"
#include "L2/ctrl/ref/dpc_ramp_f32.h"
#include "L2/pe/protect/dpc_fault.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/** 支持的最大交错并联相数。 */
#define DPC_BUCK_CVCC_MAX_PHASES 4u

/** 可编程直流源主工作模式选择。 */
#define DPC_BUCK_CVCC_MODE_CV 0u
#define DPC_BUCK_CVCC_MODE_CC 1u

/** 当前实际调节状态指示。 */
#define DPC_BUCK_CVCC_STATE_STOP  0u
#define DPC_BUCK_CVCC_STATE_CV    1u
#define DPC_BUCK_CVCC_STATE_CC    2u
#define DPC_BUCK_CVCC_STATE_FAULT 3u

/** 副环限值接管原因指示。 */
#define DPC_BUCK_CVCC_LIMIT_NONE 0u
#define DPC_BUCK_CVCC_LIMIT_NEAR 1u
#define DPC_BUCK_CVCC_LIMIT_FAST 2u

/** 主模式优先迟滞仲裁配置（enter_samples == 0 时保持传统双环直接选小）。 */
typedef struct
{
    dpc_f32_t v_band_max;                                         /**< 限压接管带宽上限 [V]，>= 0。 */
    dpc_f32_t i_band_max;                                         /**< 限流接管带宽上限 [A]，>= 0。 */
    dpc_f32_t release_delta;                                      /**< 退出接管电流回差裕量 [A]，>= 0。 */
    uint32_t  enter_samples;                                      /**< 接近限值带切入副环的连续确认拍数。 */
    uint32_t  release_samples;                                    /**< 解除副环接管的连续确认拍数（>= 1）。 */
} dpc_buck_cvcc_priority_f32_t;

/** 多相 CV/CC 可编程同步 Buck 初始化配置参数（CPU 初始化阶段使用）。 */
typedef struct
{
    uint32_t         phase_count;                                 /**< 并联总相数 [1, 4]。 */
    dpc_f32_t        ts;                                          /**< 快环控制周期 [s]，[1e-6, 1e-3]。 */
    dpc_f32_t        v_slew;                                      /**< 电压参考变化斜率 [V/s]，(0, 1e6]。 */
    dpc_f32_t        i_slew;                                      /**< 电流参考变化斜率 [A/s]，(0, 1e6]。 */
    dpc_f32_t        duty_max;                                    /**< 单相占空比上限 [-]，(0, 0.99]。 */
    dpc_f32_t        v_in_min;                                    /**< 输入母线欠压门限 [V]，>= 1e-3。 */
    dpc_f32_t        v_in_max;                                    /**< 输入母线过压门限 [V]，(v_in_min, 1e6]。 */
    dpc_f32_t        v_out_trip;                                  /**< 输出极限过压门限 [V]，(0, 1e6]。 */
    dpc_f32_t        i_out_trip;                                  /**< 总输出极限过流门限 [A]，(0, 1e6]。 */
    dpc_f32_t        i_phase_trip;                                /**< 单相正向极限过流门限 [A]，(0, 1e6]。 */
    dpc_f32_t        i_reverse_trip;                              /**< 单相反向倒灌电流门限 [A]，(0, 1e6]。 */
    dpc_pi_cfg_f32_t outer_v;                                     /**< 恒压外环 PI（[V]->总电感电流 [A]）。 */
    dpc_pi_cfg_f32_t outer_i;                                     /**< 恒流外环 PI（[A]->总电感电流 [A]）。 */
    dpc_pi_cfg_f32_t inner;                                       /**< 单相电感电流内环 PI（[A]->占空比）。 */
} dpc_buck_cvcc_cfg_f32_t;

/** 快环同拍物理采样与设定输入（全 32 位定宽成员，兼容 CPU 与 CLA1）。 */
typedef struct
{
    dpc_f32_t vin;                                                /**< 输入母线电压 [V]。 */
    dpc_f32_t vout;                                               /**< 输出瞬时电压（用于快环保护）[V]。 */
    dpc_f32_t iout;                                               /**< 总输出端电流 [A]。 */
    dpc_f32_t i_phase[DPC_BUCK_CVCC_MAX_PHASES];                  /**< 各相电感电流 [A]（0..phase_count-1）。 */
    dpc_f32_t v_ref;                                              /**< 目标电压或限压上限 [V]。 */
    dpc_f32_t i_limit;                                            /**< 限流上限或目标电流 [A]。 */
    uint32_t  mode;                                               /**< DPC_BUCK_CVCC_MODE_CV / CC。 */
    uint32_t  sample_valid;                                       /**< 本拍 ADC 采样有效标志（1 有效）。 */
    uint32_t  enable;                                             /**< 闭环运行请求（0 停机，1 运行）。 */
} dpc_buck_cvcc_in_f32_t;

/** 快环单拍控制输出（全 32 位定宽成员，标量逐项清零免 RTS memcpy）。 */
typedef struct
{
    dpc_f32_t duty[DPC_BUCK_CVCC_MAX_PHASES];                     /**< 各相归一化占空比 [-]，范围 [0, duty_max]。 */
    dpc_f32_t v_cmd;                                              /**< 本拍生效的电压指令轨迹 [V]。 */
    dpc_f32_t i_cmd;                                              /**< 本拍生效的电流指令轨迹 [A]。 */
    dpc_f32_t total_current_ref;                                  /**< 单向钳位后的总电感电流参考 [A]。 */
    dpc_f32_t phase_current_ref;                                  /**< 均分至每相的电感电流参考 [A]。 */
    uint32_t  reg_state;                                          /**< DPC_BUCK_CVCC_STATE_* 当前调节模式。 */
    uint32_t  limit_reason;                                       /**< DPC_BUCK_CVCC_LIMIT_* 副环接管原因。 */
    uint32_t  pwm_enable;                                         /**< 软件级 PWM 发波许可（1 允许，0 封锁）。 */
    uint32_t  faults;                                             /**< 已锁存的故障位掩码。 */
} dpc_buck_cvcc_out_f32_t;

/** 多相 CV/CC 可编程同步 Buck 运行实例（全 32 位定宽成员，CPU 与 CLA1 布局完全一致）。 */
typedef struct
{
    dpc_pi_f32_t                 outer_v;                         /**< 恒压外环 PI 状态。 */
    dpc_pi_f32_t                 outer_i;                         /**< 恒流外环 PI 状态。 */
    dpc_pi_f32_t                 inner[DPC_BUCK_CVCC_MAX_PHASES]; /**< 各相独立电感电流内环 PI 状态。 */
    dpc_ramp_f32_t               v_ramp;                          /**< 电压软启动与在线调压斜坡。 */
    dpc_ramp_f32_t               i_ramp;                          /**< 电流软启动与在线调流斜坡。 */
    dpc_fault_t                  fault;                           /**< 故障锁存字。 */
    dpc_f32_t                    inv_phases;                      /**< 预计算相数倒数 1/N [-]，快环免除法。 */
    dpc_f32_t                    i_total_max;                     /**< 允许的最大总电感电流指令 [A]。 */
    dpc_f32_t                    duty_max;                        /**< 单相占空比上限 [-]。 */
    dpc_f32_t                    v_in_min;                        /**< 输入母线欠压门限 [V]。 */
    dpc_f32_t                    v_in_max;                        /**< 输入母线过压门限 [V]。 */
    dpc_f32_t                    v_out_trip;                      /**< 输出极限过压门限 [V]。 */
    dpc_f32_t                    i_out_trip;                      /**< 总输出极限过流门限 [A]。 */
    dpc_f32_t                    i_phase_trip;                    /**< 单相正向极限过流门限 [A]。 */
    dpc_f32_t                    i_reverse_trip;                  /**< 单相反向倒灌电流幅值门限 [A]。 */
    uint32_t                     phase_count;                     /**< 并联总相数。 */
    uint32_t                     ready;                           /**< 初始化完成标志（1 有效）。 */
    uint32_t                     armed;                           /**< 上拍使能锁存（enable==0 清零）。 */
    dpc_buck_cvcc_priority_f32_t priority;                        /**< 主模式优先迟滞配置（停机态修改）。 */
    uint32_t                     limit_reason;                    /**< 非零表示副环正在执行限值接管。 */
    uint32_t                     limit_confirm_count;             /**< 接管或退出判据连续满足的拍数。 */
    dpc_f32_t                    applied_current_ref;             /**< 上拍施加的总电感电流指令 [A]。 */
    dpc_f32_t                    startup_v_step;                  /**< CV 启动归一化相位步幅 [1/拍]。 */
    dpc_f32_t                    startup_i_step;                  /**< CC 启动归一化相位步幅 [1/拍]。 */
    dpc_f32_t                    startup_v_rise_limit;            /**< CV 启动单拍最大升压步长上限 [V/拍]。 */
    dpc_f32_t                    startup_i_rise_limit;            /**< CC 启动单拍最大升流步长上限 [A/拍]。 */
    dpc_f32_t                    startup_ticks;                   /**< 启动已推进拍数（浮点计数免整数转换）。 */
    dpc_f32_t                    startup_seed;                    /**< 使能上升沿锁存的实测预偏置起点。 */
    dpc_f32_t                    startup_goal;                    /**< 使能上升沿锁存的主模式启动目标。 */
    dpc_f32_t                    startup_step;                    /**< 本次启动锁存的归一化相位步幅。 */
    dpc_f32_t                    startup_rise_limit;              /**< 本次启动锁存的单拍最大上升步幅。 */
    uint32_t                     startup_active;                  /**< 三次 S 曲线软启动激活标志（1 激活）。 */
    uint32_t                     startup_mode;                    /**< 本次启动锁存的主模式。 */
} dpc_buck_cvcc_f32_t;

#if !DPC_TARGET_CLA
/** @brief 初始化多相 CV/CC 可编程同步 Buck 控制器；参数非法时清零安全停机。 */
dpc_status_t dpc_buck_cvcc_init_f32(dpc_buck_cvcc_f32_t *psu, const dpc_buck_cvcc_cfg_f32_t *cfg);

/** @brief 在停机态（armed == 0）配置主模式优先迟滞仲裁参数；enter_samples == 0 恢复直接选小。 */
dpc_status_t dpc_buck_cvcc_set_priority_f32(dpc_buck_cvcc_f32_t                *psu,
                                            const dpc_buck_cvcc_priority_f32_t *prio);

/** @brief 在停机态配置三次 S 曲线归一化软启动时间与峰值斜率上限（传 0 退回常规线性斜坡）。 */
dpc_status_t dpc_buck_cvcc_set_startup_profile_f32(dpc_buck_cvcc_f32_t *psu, dpc_f32_t ts, dpc_f32_t v_min_sec,
                                                   dpc_f32_t v_max_slew, dpc_f32_t i_min_sec, dpc_f32_t i_max_slew);

/** @brief 停机确认（armed == 0）后清除锁存故障并复位全部环路状态。 */
dpc_status_t dpc_buck_cvcc_clear_f32(dpc_buck_cvcc_f32_t *psu);
#endif

/* 内部辅助：按标量字段逐一清零输出结构，避免 CLA 编译器生成外部 RTS memcpy 调用。 */
DPC_STATIC_INLINE void dpc_priv_buck_cvcc_zero_out_f32(dpc_buck_cvcc_out_f32_t *out)
{
    for (uint16_t k = 0u; k < (uint16_t)DPC_BUCK_CVCC_MAX_PHASES; ++k)
    {
        out->duty[k] = 0.0f;
    }
    out->v_cmd             = 0.0f;
    out->i_cmd             = 0.0f;
    out->total_current_ref = 0.0f;
    out->phase_current_ref = 0.0f;
    out->reg_state         = DPC_BUCK_CVCC_STATE_STOP;
    out->limit_reason      = DPC_BUCK_CVCC_LIMIT_NONE;
    out->pwm_enable        = 0u;
    out->faults            = 0u;
}

/* 内部辅助：有界非负计数比较 a >= b（范围 [0, 2^24] 内经单条 MI32TOF32 转 f32 比较，免移位且规避 CLA1 #30013-D）。 */
DPC_STATIC_INLINE uint16_t dpc_priv_buck_cvcc_cnt_ge(uint32_t a, uint32_t b)
{
    return (uint16_t)(((dpc_f32_t)(int32_t)a >= (dpc_f32_t)(int32_t)b) ? 1u : 0u);
}

/* 内部辅助：内联预置 PI 积分与输出状态，消除 CLA1 对 CPU 编译单元 dpc_pi_reset_f32 的跨核符号依赖。 */
DPC_STATIC_INLINE void dpc_priv_buck_cvcc_pi_preset_f32(dpc_pi_f32_t *pi, dpc_f32_t preset)
{
    const dpc_f32_t clamped = dpc_clamp_f32(preset, pi->out_min, pi->out_max);
    pi->integ = dpc_clamp_f32(clamped, dpc_min_f32(0.0f, pi->out_min), dpc_max_f32(0.0f, pi->out_max));
    pi->out   = clamped;
    pi->is_saturated = 0u;
}

/* 内部辅助：内联预置与推进线性斜坡，消除 CLA1 对 CPU 编译单元 dpc_ramp_* 的跨核符号依赖。 */
DPC_STATIC_INLINE void dpc_priv_buck_cvcc_ramp_reset_f32(dpc_ramp_f32_t *ramp, dpc_f32_t preset)
{
    ramp->value = preset;
}

DPC_STATIC_INLINE dpc_f32_t dpc_priv_buck_cvcc_ramp_step_f32(dpc_ramp_f32_t *ramp, dpc_f32_t goal)
{
    const dpc_f32_t diff = goal - ramp->value;
    if (diff > ramp->rise)
    {
        ramp->value += ramp->rise;
    }
    else if (diff < -ramp->fall)
    {
        ramp->value -= ramp->fall;
    }
    else
    {
        ramp->value = goal;
    }
    return ramp->value;
}

/* 内部辅助：复位双外环、各相内环、参考斜坡及软启动/仲裁状态。 */
DPC_STATIC_INLINE void dpc_priv_buck_cvcc_reset_loops_f32(dpc_buck_cvcc_f32_t *psu)
{
    dpc_priv_buck_cvcc_pi_preset_f32(&psu->outer_v, 0.0f);
    dpc_priv_buck_cvcc_pi_preset_f32(&psu->outer_i, 0.0f);
    for (uint16_t k = 0u; k < (uint16_t)DPC_BUCK_CVCC_MAX_PHASES; ++k)
    {
        dpc_priv_buck_cvcc_pi_preset_f32(&psu->inner[k], 0.0f);
    }
    dpc_priv_buck_cvcc_ramp_reset_f32(&psu->v_ramp, 0.0f);
    dpc_priv_buck_cvcc_ramp_reset_f32(&psu->i_ramp, 0.0f);
    psu->limit_reason        = DPC_BUCK_CVCC_LIMIT_NONE;
    psu->limit_confirm_count = 0u;
    psu->applied_current_ref = 0.0f;
    psu->startup_active      = 0u;
}

/* 内部辅助：复用已计算的比例项 p = Kp * err 执行条件积分抗饱和 PI，省去跟踪反算时的重复乘法。 */
DPC_FORCE_INLINE dpc_f32_t dpc_priv_buck_cvcc_pi_with_p_f32(dpc_pi_f32_t *pi, dpc_f32_t err, dpc_f32_t prop)
{
    DPC_ASSERT(pi != NULL);
    const dpc_f32_t integral  = pi->integ + pi->ki_ts * err;
    const dpc_f32_t raw       = prop + integral;
    dpc_f32_t       output    = raw;
    uint32_t        saturated = 0u;
    if (raw > pi->out_max)
    {
        output    = pi->out_max;
        saturated = 1u;
        if (err < 0.0f)
        {
            pi->integ = integral;
        }
    }
    else if (raw < pi->out_min)
    {
        output    = pi->out_min;
        saturated = 1u;
        if (err > 0.0f)
        {
            pi->integ = integral;
        }
    }
    else
    {
        pi->integ = integral;
    }
    pi->out          = output;
    pi->is_saturated = saturated;
    return output;
}

/* 内部辅助：校验本拍输入有限性、工作模式与功率级绝对保护红线。 */
DPC_STATIC_INLINE uint32_t dpc_priv_buck_cvcc_check_in_f32(const dpc_buck_cvcc_f32_t    *psu,
                                                           const dpc_buck_cvcc_in_f32_t *in, uint32_t phase_count)
{
    const uint32_t mode_ok = (uint32_t)((in->mode == DPC_BUCK_CVCC_MODE_CV) || (in->mode == DPC_BUCK_CVCC_MODE_CC));
    if ((in->sample_valid != 1u) || (mode_ok == 0u) || !dpc_isfinite_f32(in->vin) || !dpc_isfinite_f32(in->vout) ||
        !dpc_isfinite_f32(in->iout) || !dpc_isfinite_f32(in->v_ref) || !dpc_isfinite_f32(in->i_limit) ||
        (in->v_ref < 0.0f) || (in->v_ref >= psu->v_out_trip) || (in->i_limit < 0.0f) ||
        (in->i_limit >= psu->i_out_trip))
    {
        return DPC_FAULT_INPUT;
    }

    uint32_t       mask   = 0u;
    const uint16_t phases = (uint16_t)phase_count;
    for (uint16_t k = 0u; k < phases; ++k)
    {
        if (!dpc_isfinite_f32(in->i_phase[k]))
        {
            return DPC_FAULT_INPUT;
        }
        if ((in->i_phase[k] >= psu->i_phase_trip) || (in->i_phase[k] <= -psu->i_reverse_trip))
        {
            mask |= DPC_FAULT_OVERCURRENT;
        }
    }
    if ((in->iout >= psu->i_out_trip) || (in->iout <= -(psu->i_reverse_trip * (dpc_f32_t)(int32_t)phase_count)))
    {
        mask |= DPC_FAULT_OVERCURRENT;
    }
    if ((in->vin < psu->v_in_min) || (in->vin > psu->v_in_max))
    {
        mask |= DPC_FAULT_BUS;
    }
    if ((in->vout >= psu->v_out_trip) || (in->vout < -1.0f))
    {
        mask |= DPC_FAULT_OVERVOLTAGE;
    }
    return mask;
}

/* 内部辅助：使能上升沿按实测输出电压预置软启动与内环占空比，消除同步下管吸流倒灌。 */
DPC_STATIC_INLINE void dpc_priv_buck_cvcc_prebias_f32(dpc_buck_cvcc_f32_t *psu, const dpc_buck_cvcc_in_f32_t *in,
                                                      dpc_f32_t vout_feedback, uint32_t phase_count)
{
    const dpc_f32_t v_seed    = dpc_clamp_f32(vout_feedback, 0.0f, in->v_ref);
    const dpc_f32_t i_seed    = dpc_clamp_f32(in->iout, 0.0f, in->i_limit);
    const dpc_f32_t duty_seed = dpc_clamp_f32(vout_feedback / in->vin, 0.0f, psu->duty_max);
    dpc_priv_buck_cvcc_ramp_reset_f32(&psu->v_ramp, v_seed);
    dpc_priv_buck_cvcc_ramp_reset_f32(&psu->i_ramp, i_seed);
    dpc_priv_buck_cvcc_pi_preset_f32(&psu->outer_v, i_seed);
    dpc_priv_buck_cvcc_pi_preset_f32(&psu->outer_i, i_seed);
    psu->applied_current_ref = dpc_clamp_f32(i_seed, 0.0f, psu->i_total_max);
    const uint16_t phases    = (uint16_t)phase_count;
    for (uint16_t k = 0u; k < phases; ++k)
    {
        dpc_priv_buck_cvcc_pi_preset_f32(&psu->inner[k], duty_seed);
    }
}

/* 内部辅助：使能上升沿锁存三次 S 曲线软启动轨迹参数。 */
DPC_FORCE_INLINE void dpc_priv_buck_cvcc_startup_begin_f32(dpc_buck_cvcc_f32_t          *psu,
                                                           const dpc_buck_cvcc_in_f32_t *in)
{
    const uint32_t  is_cv      = (uint32_t)(in->mode == DPC_BUCK_CVCC_MODE_CV);
    const dpc_f32_t cap        = (is_cv != 0u) ? psu->startup_v_rise_limit : psu->startup_i_rise_limit;
    psu->startup_seed          = (is_cv != 0u) ? psu->v_ramp.value : psu->i_ramp.value;
    psu->startup_goal          = (is_cv != 0u) ? in->v_ref : in->i_limit;
    psu->startup_step          = (is_cv != 0u) ? psu->startup_v_step : psu->startup_i_step;
    psu->startup_rise_limit    = (cap > 0.0f) ? cap : ((is_cv != 0u) ? psu->v_ramp.rise : psu->i_ramp.rise);
    psu->startup_ticks         = 0.0f;
    psu->startup_mode          = in->mode;
    psu->startup_active        = (uint32_t)((psu->startup_step > 0.0f) && (psu->startup_step <= 1.0f) &&
                                            (psu->startup_goal > psu->startup_seed));
}

/* 内部辅助：三次 S 曲线（3u^2 - 2u^3）无除法单拍软启动推进，完成后无缝交接常规斜坡。 */
DPC_FORCE_INLINE dpc_f32_t dpc_priv_buck_cvcc_startup_cmd_f32(dpc_buck_cvcc_f32_t *psu, dpc_ramp_f32_t *ramp,
                                                              dpc_f32_t goal)
{
    if (psu->startup_active != 0u)
    {
        psu->startup_ticks += 1.0f;
        const dpc_f32_t u     = dpc_min_f32(1.0f, psu->startup_ticks * psu->startup_step);
        const dpc_f32_t shape = u * u * (3.0f - 2.0f * u);
        const dpc_f32_t next  = psu->startup_seed + (psu->startup_goal - psu->startup_seed) * shape;
        ramp->value           = dpc_min_f32(dpc_min_f32(goal, psu->startup_goal),
                                            dpc_min_f32(ramp->value + psu->startup_rise_limit,
                                                        dpc_max_f32(ramp->value, next)));
        if (u >= 1.0f)
        {
            psu->startup_active = 0u;
        }
        return ramp->value;
    }
    return dpc_priv_buck_cvcc_ramp_step_f32(ramp, goal);
}

/* 内部辅助：主模式优先迟滞与快速越限接管仲裁。 */
DPC_FORCE_INLINE dpc_f32_t dpc_priv_buck_cvcc_select_priority_f32(dpc_buck_cvcc_f32_t *psu, dpc_f32_t main_ref,
                                                                  dpc_f32_t limit_ref, dpc_f32_t headroom,
                                                                  dpc_f32_t band, uint32_t fast_limit,
                                                                  uint32_t *limiting)
{
    const uint32_t was_limiting = (uint32_t)(psu->limit_reason != DPC_BUCK_CVCC_LIMIT_NONE);
    if (fast_limit != 0u)
    {
        psu->limit_reason        = DPC_BUCK_CVCC_LIMIT_FAST;
        psu->limit_confirm_count = 0u;
        *limiting                = 1u;
        return dpc_min_f32(limit_ref, dpc_min_f32(main_ref, psu->applied_current_ref));
    }

    const uint32_t can_leave = (uint32_t)((main_ref < (limit_ref - psu->priority.release_delta)) ||
                                          ((headroom >= (2.0f * band)) && (main_ref <= limit_ref)));
    const uint32_t can_enter = (uint32_t)((headroom <= band) && (limit_ref < main_ref));
    const uint32_t qualifies = (was_limiting != 0u) ? can_leave : can_enter;
    const uint32_t required  = (was_limiting != 0u) ? psu->priority.release_samples : psu->priority.enter_samples;
    if (qualifies == 0u)
    {
        psu->limit_confirm_count = 0u;
    }
    else
    {
        ++psu->limit_confirm_count;
        if (dpc_priv_buck_cvcc_cnt_ge(psu->limit_confirm_count, required) != 0u)
        {
            psu->limit_reason        = (was_limiting != 0u) ? DPC_BUCK_CVCC_LIMIT_NONE : DPC_BUCK_CVCC_LIMIT_NEAR;
            psu->limit_confirm_count = 0u;
        }
    }

    *limiting                = (uint32_t)(psu->limit_reason != DPC_BUCK_CVCC_LIMIT_NONE);
    const dpc_f32_t selected = (*limiting != 0u) ? dpc_min_f32(limit_ref, main_ref) : main_ref;
    return (*limiting != was_limiting) ? dpc_min_f32(selected, psu->applied_current_ref) : selected;
}

/**
 * @brief 执行一拍多相 CV/CC 可编程同步 Buck 闭环控制（快环保护电压 in->vout 与调节反馈 vout_feedback 分离）。
 * @param[in,out] psu           同一执行上下文独占的控制器实例。
 * @param[in]     in            本拍电压电流采样与目标设定（in->vout 用于快环过压与原始越限保护）。
 * @param[in]     vout_feedback 用于电压外环调节与预偏置播种的输出电压反馈 [V]（可传入抗毛刺滤波值）。
 * @param[out]    out           完整覆写的各相占空比、CV/CC 调节状态、发波许可与故障字。
 * @note 快速中断或 CLA1 任务调用；单向直流源总电流严格钳位于 [0, i_total_max] 防止母线倒灌泵升。
 */
DPC_FORCE_INLINE void dpc_buck_cvcc_fast_step_with_vout_f32(dpc_buck_cvcc_f32_t          *psu,
                                                            const dpc_buck_cvcc_in_f32_t *in,
                                                            dpc_f32_t                     vout_feedback,
                                                            dpc_buck_cvcc_out_f32_t      *out)
{
    if (out == NULL)
    {
        return;
    }
    if ((psu == NULL) || (psu->ready == 0u) || (psu->phase_count == 0u) ||
        ((psu->phase_count & ~UINT32_C(0xFFFF)) != 0u) ||
        ((dpc_f32_t)(int32_t)psu->phase_count > (dpc_f32_t)DPC_BUCK_CVCC_MAX_PHASES))
    {
        dpc_priv_buck_cvcc_zero_out_f32(out);
        out->reg_state = DPC_BUCK_CVCC_STATE_FAULT;
        out->faults    = DPC_FAULT_INPUT;
        return;
    }
    if ((in == NULL) || ((in->enable & ~UINT32_C(1)) != 0u))
    {
        dpc_priv_buck_cvcc_zero_out_f32(out);
        psu->armed = 1u;
        psu->fault.active |= DPC_FAULT_INPUT;
        dpc_priv_buck_cvcc_reset_loops_f32(psu);
        out->reg_state = DPC_BUCK_CVCC_STATE_FAULT;
        out->faults    = psu->fault.active;
        return;
    }
    if (in->enable == 0u)
    {
        dpc_priv_buck_cvcc_zero_out_f32(out);
        dpc_priv_buck_cvcc_reset_loops_f32(psu);
        psu->armed     = 0u;
        out->faults    = psu->fault.active;
        out->reg_state = (psu->fault.active != 0u) ? DPC_BUCK_CVCC_STATE_FAULT : DPC_BUCK_CVCC_STATE_STOP;
        return;
    }

    const uint32_t phase_count = psu->phase_count;
    const uint32_t was_armed   = psu->armed;
    psu->armed                 = 1u;
    psu->fault.active |= dpc_priv_buck_cvcc_check_in_f32(psu, in, phase_count);
    if ((psu->fault.active == 0u) && !dpc_isfinite_f32(vout_feedback))
    {
        psu->fault.active |= DPC_FAULT_NUMERIC;
    }
    if (psu->fault.active != 0u)
    {
        dpc_priv_buck_cvcc_zero_out_f32(out);
        dpc_priv_buck_cvcc_reset_loops_f32(psu);
        out->reg_state = DPC_BUCK_CVCC_STATE_FAULT;
        out->faults    = psu->fault.active;
        return;
    }
    if (was_armed == 0u)
    {
        dpc_priv_buck_cvcc_prebias_f32(psu, in, vout_feedback, phase_count);
        dpc_priv_buck_cvcc_startup_begin_f32(psu, in);
    }

    if ((psu->startup_active != 0u) && (in->mode != psu->startup_mode))
    {
        psu->startup_active = 0u;
    }
    dpc_f32_t v_cmd;
    dpc_f32_t i_cmd;
    if (in->mode == DPC_BUCK_CVCC_MODE_CV)
    {
        v_cmd = dpc_priv_buck_cvcc_startup_cmd_f32(psu, &psu->v_ramp, in->v_ref);
        i_cmd = in->i_limit;
        dpc_priv_buck_cvcc_ramp_reset_f32(&psu->i_ramp, dpc_clamp_f32(in->iout, 0.0f, in->i_limit));
    }
    else
    {
        v_cmd = in->v_ref;
        i_cmd = dpc_priv_buck_cvcc_startup_cmd_f32(psu, &psu->i_ramp, in->i_limit);
        dpc_priv_buck_cvcc_ramp_reset_f32(&psu->v_ramp, dpc_clamp_f32(vout_feedback, 0.0f, in->v_ref));
    }

    const uint32_t  use_priority   = (uint32_t)(psu->priority.enter_samples != 0u);
    const uint32_t  main_cv        = (uint32_t)(in->mode == DPC_BUCK_CVCC_MODE_CV);
    const dpc_f32_t limit          = (main_cv != 0u) ? i_cmd : v_cmd;
    const dpc_f32_t limit_fb       = (main_cv != 0u) ? in->iout : vout_feedback;
    const dpc_f32_t raw_limit_fb   = (main_cv != 0u) ? in->iout : in->vout;
    const dpc_f32_t band_max       = (main_cv != 0u) ? psu->priority.i_band_max : psu->priority.v_band_max;
    const dpc_f32_t band           = dpc_min_f32(band_max, 0.05f * limit);
    const dpc_f32_t headroom       = limit - limit_fb;
    const uint32_t  fast_limit     = (uint32_t)((use_priority != 0u) &&
                                                ((limit <= 0.0f) || (raw_limit_fb > (limit + 2.0f * band)) ||
                                                 ((headroom < 0.0f) && (raw_limit_fb > limit))));
    const dpc_f32_t voltage_for_pi = ((fast_limit != 0u) && (main_cv == 0u)) ? dpc_max_f32(vout_feedback, in->vout)
                                                                             : vout_feedback;

    const dpc_f32_t err_v = v_cmd - voltage_for_pi;
    const dpc_f32_t err_i = i_cmd - in->iout;
    const dpc_f32_t p_v   = psu->outer_v.kp * err_v;
    const dpc_f32_t p_i   = psu->outer_i.kp * err_i;
    const dpc_f32_t i_cv  = dpc_priv_buck_cvcc_pi_with_p_f32(&psu->outer_v, err_v, p_v);
    const dpc_f32_t i_cc  = dpc_priv_buck_cvcc_pi_with_p_f32(&psu->outer_i, err_i, p_i);

    uint32_t  state = DPC_BUCK_CVCC_STATE_CV;
    dpc_f32_t i_tot = i_cv;
    if (use_priority != 0u)
    {
        const dpc_f32_t main_ref  = (main_cv != 0u) ? i_cv : i_cc;
        const dpc_f32_t limit_ref = (main_cv != 0u) ? i_cc : i_cv;
        uint32_t        limiting  = 0u;
        i_tot = dpc_priv_buck_cvcc_select_priority_f32(psu, main_ref, limit_ref, headroom, band, fast_limit, &limiting);
        if (limit <= 0.0f)
        {
            i_tot = 0.0f;
        }
        state = (main_cv != limiting) ? DPC_BUCK_CVCC_STATE_CV : DPC_BUCK_CVCC_STATE_CC;
    }
    else if (i_cc < i_cv)
    {
        i_tot = i_cc;
        state = DPC_BUCK_CVCC_STATE_CC;
    }
    else
    {
        psu->limit_reason = DPC_BUCK_CVCC_LIMIT_NONE;
    }

    i_tot = dpc_clamp_f32(i_tot, 0.0f, psu->i_total_max);
    if ((state == DPC_BUCK_CVCC_STATE_CC) || ((use_priority != 0u) && (i_tot < i_cv)))
    {
        dpc_priv_buck_cvcc_pi_preset_f32(&psu->outer_v, i_tot - p_v);
    }
    if ((state == DPC_BUCK_CVCC_STATE_CV) || ((use_priority != 0u) && (i_tot < i_cc)))
    {
        dpc_priv_buck_cvcc_pi_preset_f32(&psu->outer_i, i_tot - p_i);
    }
    psu->applied_current_ref = i_tot;

    const dpc_f32_t i_ph_ref  = i_tot * psu->inv_phases;
    uint32_t        finite_ok = (uint32_t)(dpc_isfinite_f32(v_cmd) && dpc_isfinite_f32(i_cmd) &&
                                           dpc_isfinite_f32(i_tot) && dpc_isfinite_f32(i_ph_ref));
    const uint16_t phases = (uint16_t)phase_count;
    for (uint16_t k = 0u; k < phases; ++k)
    {
        const dpc_f32_t d = dpc_clamp_f32(dpc_pi_run_f32(&psu->inner[k], i_ph_ref - in->i_phase[k]), 0.0f,
                                          psu->duty_max);
        out->duty[k]      = d;
        if (!dpc_isfinite_f32(d))
        {
            finite_ok = 0u;
        }
    }
    if (finite_ok == 0u)
    {
        psu->fault.active |= DPC_FAULT_NUMERIC;
        dpc_priv_buck_cvcc_reset_loops_f32(psu);
        dpc_priv_buck_cvcc_zero_out_f32(out);
        out->reg_state = DPC_BUCK_CVCC_STATE_FAULT;
        out->faults    = psu->fault.active;
        return;
    }

    for (uint16_t k = phases; k < (uint16_t)DPC_BUCK_CVCC_MAX_PHASES; ++k)
    {
        out->duty[k] = 0.0f;
    }
    out->v_cmd             = v_cmd;
    out->i_cmd             = i_cmd;
    out->total_current_ref = i_tot;
    out->phase_current_ref = i_ph_ref;
    out->reg_state         = state;
    out->limit_reason      = psu->limit_reason;
    out->pwm_enable        = 1u;
    out->faults            = 0u;
}

/** @brief 执行一拍多相 CV/CC 可编程同步 Buck 闭环控制（保护与电压调节共用同一 in->vout 样本）。 */
DPC_FORCE_INLINE void dpc_buck_cvcc_fast_step_f32(dpc_buck_cvcc_f32_t *psu, const dpc_buck_cvcc_in_f32_t *in,
                                                  dpc_buck_cvcc_out_f32_t *out)
{
    dpc_buck_cvcc_fast_step_with_vout_f32(psu, in, (in != NULL) ? in->vout : 0.0f, out);
}

#ifdef __cplusplus
}
#endif

#endif /* DPC_BUCK_CVCC_F32_H */
