/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file    dpc_buck_cvcc_f32.c
 * @brief   多相交错并联 CV/CC 可编程同步 Buck 直流源初始化、仲裁/软启动配置与停机清故障实现。
 */
#include "L3/app/power/dcdc/dpc_buck_cvcc_f32.h"

static uint32_t dpc_priv_buck_cvcc_cfg_finite(const dpc_buck_cvcc_cfg_f32_t *cfg)
{
    return (uint32_t)(dpc_isfinite_f32(cfg->ts) && dpc_isfinite_f32(cfg->v_slew) && dpc_isfinite_f32(cfg->i_slew) &&
                      dpc_isfinite_f32(cfg->duty_max) && dpc_isfinite_f32(cfg->v_in_min) &&
                      dpc_isfinite_f32(cfg->v_in_max) && dpc_isfinite_f32(cfg->v_out_trip) &&
                      dpc_isfinite_f32(cfg->i_out_trip) && dpc_isfinite_f32(cfg->i_phase_trip) &&
                      dpc_isfinite_f32(cfg->i_reverse_trip));
}

static uint32_t dpc_priv_buck_cvcc_pi_valid(const dpc_buck_cvcc_cfg_f32_t *cfg)
{
    const dpc_f32_t max_gain = 1.0e6f;
    if ((cfg->outer_v.ts < cfg->ts) || (cfg->outer_v.ts > cfg->ts) || (cfg->outer_i.ts < cfg->ts) ||
        (cfg->outer_i.ts > cfg->ts) || (cfg->inner.ts < cfg->ts) || (cfg->inner.ts > cfg->ts))
    {
        return 0u;
    }
    if ((cfg->outer_v.kp > max_gain) || (cfg->outer_v.ki > max_gain) || (cfg->outer_i.kp > max_gain) ||
        (cfg->outer_i.ki > max_gain) || (cfg->inner.kp > max_gain) || (cfg->inner.ki > max_gain))
    {
        return 0u;
    }
    if ((cfg->outer_v.out_min > 0.0f) || (cfg->outer_v.out_max <= 0.0f) || (cfg->outer_i.out_min > 0.0f) ||
        (cfg->outer_i.out_max <= 0.0f) || (cfg->inner.out_min < 0.0f) || (cfg->inner.out_max <= 0.0f) ||
        (cfg->inner.out_max > cfg->duty_max))
    {
        return 0u;
    }
    return 1u;
}

/** @brief 初始化多相交错 CV/CC 可编程同步 Buck 控制器实例。
 *  @details 校验物理边界与三组 PI 增益上界，预计算相数倒数 1/N，初始化双外环、各相内环与参考斜坡。
 *  @param[out] psu 控制器实例指针（不可为 NULL）。
 *  @param[in]  cfg 连续域参数与保护边界配置。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针或非有限值；DPC_ERR_RANGE 参数越界。
 *  @note 仅 CPU 初始化阶段调用；失败时实例清零并保持关闭状态。
 */
dpc_status_t dpc_buck_cvcc_init_f32(dpc_buck_cvcc_f32_t *psu, const dpc_buck_cvcc_cfg_f32_t *cfg)
{
    if (psu == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_buck_cvcc_f32_t empty = {0};
    *psu                                   = empty;
    if ((cfg == NULL) || (dpc_priv_buck_cvcc_cfg_finite(cfg) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->phase_count < 1u) || (cfg->phase_count > DPC_BUCK_CVCC_MAX_PHASES) || (cfg->ts < 1.0e-6f) ||
        (cfg->ts > 1.0e-3f) || (cfg->v_slew <= 0.0f) || (cfg->v_slew > 1.0e6f) || (cfg->i_slew <= 0.0f) ||
        (cfg->i_slew > 1.0e6f) || (cfg->duty_max <= 0.0f) || (cfg->duty_max > 0.99f) || (cfg->v_in_min < 1.0e-3f) ||
        (cfg->v_in_max <= cfg->v_in_min) || (cfg->v_in_max > 1.0e6f) || (cfg->v_out_trip <= 0.0f) ||
        (cfg->v_out_trip > 1.0e6f) || (cfg->i_out_trip <= 0.0f) || (cfg->i_out_trip > 1.0e6f) ||
        (cfg->i_phase_trip <= 0.0f) || (cfg->i_phase_trip > 1.0e6f) || (cfg->i_reverse_trip <= 0.0f) ||
        (cfg->i_reverse_trip > 1.0e6f) || (dpc_priv_buck_cvcc_pi_valid(cfg) == 0u))
    {
        return DPC_ERR_RANGE;
    }
    if ((dpc_pi_init_f32(&psu->outer_v, &cfg->outer_v) != DPC_OK) ||
        (dpc_pi_init_f32(&psu->outer_i, &cfg->outer_i) != DPC_OK) ||
        (dpc_ramp_init_f32(&psu->v_ramp, cfg->v_slew, cfg->v_slew, cfg->ts) != DPC_OK) ||
        (dpc_ramp_init_f32(&psu->i_ramp, cfg->i_slew, cfg->i_slew, cfg->ts) != DPC_OK))
    {
        *psu = empty;
        return DPC_ERR_RANGE;
    }
    for (uint32_t k = 0u; k < cfg->phase_count; ++k)
    {
        if (dpc_pi_init_f32(&psu->inner[k], &cfg->inner) != DPC_OK)
        {
            *psu = empty;
            return DPC_ERR_RANGE;
        }
    }

    const dpc_f32_t outer_cap = dpc_min_f32(cfg->outer_v.out_max, cfg->outer_i.out_max);
    const dpc_f32_t phase_cap = cfg->i_phase_trip * (dpc_f32_t)cfg->phase_count;
    psu->inv_phases           = 1.0f / (dpc_f32_t)cfg->phase_count;
    psu->i_total_max          = dpc_min_f32(outer_cap, phase_cap);
    psu->duty_max             = cfg->duty_max;
    psu->v_in_min             = cfg->v_in_min;
    psu->v_in_max             = cfg->v_in_max;
    psu->v_out_trip           = cfg->v_out_trip;
    psu->i_out_trip           = cfg->i_out_trip;
    psu->i_phase_trip         = cfg->i_phase_trip;
    psu->i_reverse_trip       = cfg->i_reverse_trip;
    psu->phase_count          = cfg->phase_count;
    psu->ready                = 1u;
    return DPC_OK;
}

/** @brief 在停机态（armed == 0）配置主模式优先迟滞仲裁参数。
 *  @param[in,out] psu  已初始化且处于停机态的控制器实例。
 *  @param[in]     prio 优先迟滞参数指针；enter_samples 为 0 时关闭迟滞回到直接选小。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针或非有限值；DPC_ERR_RANGE 门限越界；DPC_ERR_STATE 运行中禁止改写。
 */
dpc_status_t dpc_buck_cvcc_set_priority_f32(dpc_buck_cvcc_f32_t                *psu,
                                            const dpc_buck_cvcc_priority_f32_t *prio)
{
    if ((psu == NULL) || (prio == NULL))
    {
        return DPC_ERR_PARAM;
    }
    if ((psu->ready == 0u) || (psu->armed != 0u))
    {
        return DPC_ERR_STATE;
    }
    if (!dpc_isfinite_f32(prio->v_band_max) || !dpc_isfinite_f32(prio->i_band_max) ||
        !dpc_isfinite_f32(prio->release_delta))
    {
        return DPC_ERR_PARAM;
    }
    if ((prio->v_band_max < 0.0f) || (prio->v_band_max > psu->v_out_trip) || (prio->i_band_max < 0.0f) ||
        (prio->i_band_max > psu->i_out_trip) || (prio->release_delta < 0.0f) ||
        (prio->release_delta > psu->i_out_trip) || (prio->enter_samples > 100000u) ||
        (prio->release_samples > 100000u) || ((prio->enter_samples > 0u) && (prio->release_samples == 0u)))
    {
        return DPC_ERR_RANGE;
    }
    psu->priority            = *prio;
    psu->limit_reason        = DPC_BUCK_CVCC_LIMIT_NONE;
    psu->limit_confirm_count = 0u;
    return DPC_OK;
}

/** @brief 在停机态配置三次 S 曲线归一化软启动时间与单拍最大斜率上限。
 *  @param[in,out] psu        已初始化且处于停机态的控制器实例。
 *  @param[in]     ts         快环采样周期 [s]，范围 [1e-6, 1e-3]。
 *  @param[in]     v_min_sec  CV 启动最短归一化持续时间 [s]（传 0 关闭 CV S 曲线）。
 *  @param[in]     v_max_slew CV 启动峰值斜率上限 [V/s]（>= 0，传 0 沿用 v_ramp 斜率）。
 *  @param[in]     i_min_sec  CC 启动最短归一化持续时间 [s]（传 0 关闭 CC S 曲线）。
 *  @param[in]     i_max_slew CC 启动峰值斜率上限 [A/s]（>= 0，传 0 沿用 i_ramp 斜率）。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE / DPC_ERR_STATE。
 */
dpc_status_t dpc_buck_cvcc_set_startup_profile_f32(dpc_buck_cvcc_f32_t *psu, dpc_f32_t ts, dpc_f32_t v_min_sec,
                                                   dpc_f32_t v_max_slew, dpc_f32_t i_min_sec, dpc_f32_t i_max_slew)
{
    if (psu == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((psu->ready == 0u) || (psu->armed != 0u))
    {
        return DPC_ERR_STATE;
    }
    if (!dpc_isfinite_f32(ts) || !dpc_isfinite_f32(v_min_sec) || !dpc_isfinite_f32(v_max_slew) ||
        !dpc_isfinite_f32(i_min_sec) || !dpc_isfinite_f32(i_max_slew))
    {
        return DPC_ERR_PARAM;
    }
    if ((ts < 1.0e-6f) || (ts > 1.0e-3f) || (v_min_sec < 0.0f) || (v_min_sec > 600.0f) || (v_max_slew < 0.0f) ||
        (v_max_slew > 1.0e6f) || (i_min_sec < 0.0f) || (i_min_sec > 600.0f) || (i_max_slew < 0.0f) ||
        (i_max_slew > 1.0e6f))
    {
        return DPC_ERR_RANGE;
    }
    if (((v_min_sec > 0.0f) && (v_min_sec < ts)) || ((i_min_sec > 0.0f) && (i_min_sec < ts)))
    {
        return DPC_ERR_RANGE;
    }
    psu->startup_v_step       = (v_min_sec > 0.0f) ? (ts / v_min_sec) : 0.0f;
    psu->startup_i_step       = (i_min_sec > 0.0f) ? (ts / i_min_sec) : 0.0f;
    psu->startup_v_rise_limit = v_max_slew * ts;
    psu->startup_i_rise_limit = i_max_slew * ts;
    psu->startup_active       = 0u;
    return DPC_OK;
}

/** @brief 停机确认（armed == 0）后清除多相 CV/CC Buck 锁存故障并复位控制状态。
 *  @param[in,out] psu 已初始化的控制器实例。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_STATE 未初始化或未确认停机。
 *  @note 须在外部明确观测到 enable == 0 后串行调用。
 */
dpc_status_t dpc_buck_cvcc_clear_f32(dpc_buck_cvcc_f32_t *psu)
{
    if (psu == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((psu->ready == 0u) || (psu->armed != 0u))
    {
        return DPC_ERR_STATE;
    }
    dpc_fault_clear(&psu->fault, psu->fault.active);
    dpc_priv_buck_cvcc_reset_loops_f32(psu);
    return DPC_OK;
}
