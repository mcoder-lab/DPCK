/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_pi_f32.c。 */
/** @file dpc_pi_f64.c
 *  @brief 双精度并联 PI 的 CPU 初始化与复位。
 *  @details 连续域积分增益通过 Ki·Ts 转为单拍增益，快速路径无需乘采样周期。
 *  @par 参考文献
 *  K. J. Åström and T. Hägglund, Advanced PID Control, ISA, 2006.
 */
#include "L2/ctrl/controller/dpc_pi_f64.h"
#include "L0/core/dpc_finite.h"
#include "L1/math/dpc_basic_f64.h"
#include "L0/core/dpc_numeric.h"

dpc_status_t dpc_pi_init_f64(dpc_pi_f64_t *pi, const dpc_pi_cfg_f64_t *cfg)
{
    if (pi == NULL)
    {
        return DPC_ERR_PARAM;
    }

    /* 写入全部成员，包括错误返回时的安全值。 */
    pi->kp           = 0.0;
    pi->ki_ts        = 0.0;
    pi->out_min      = 0.0;
    pi->out_max      = 0.0;
    pi->integ        = 0.0;
    pi->out          = 0.0;
    pi->is_saturated = 0u;

    if ((cfg == NULL) || !dpc_isfinite_f64(cfg->kp) || !dpc_isfinite_f64(cfg->ki) || !dpc_isfinite_f64(cfg->ts) ||
        !dpc_isfinite_f64(cfg->out_min) || !dpc_isfinite_f64(cfg->out_max))
    {
        return DPC_ERR_PARAM;
    }

    if ((cfg->kp < 0.0) || (cfg->ki < 0.0) || (cfg->ts <= 0.0) || (cfg->out_min >= cfg->out_max))
    {
        return DPC_ERR_RANGE;
    }

    /* 在乘法前判定上界；保守拒绝商舍入到的边界值。
     * 当 Ts ≤ 1 时，Ki·Ts 不会溢出，跳过初始化时的除法。
     */
    if ((cfg->ts > 1.0) && (cfg->ki >= (DBL_MAX / cfg->ts)))
    {
        return DPC_ERR_RANGE;
    }

    pi->kp      = cfg->kp;
    pi->ki_ts   = cfg->ki * cfg->ts;
    pi->out_min = cfg->out_min;
    pi->out_max = cfg->out_max;
    /* 单极性输出限幅，积分状态从 0 开始；后续由抗饱和条件维持有界。 */
    pi->out = dpc_clamp_f64(0.0, pi->out_min, pi->out_max);
    return DPC_OK;
}

dpc_status_t dpc_pi_update_cfg_f64(dpc_pi_f64_t *pi, const dpc_pi_cfg_f64_t *cfg)
{
    if (pi == NULL)
    {
        return DPC_ERR_PARAM;
    }
    dpc_pi_f64_t checked;
    const dpc_status_t status = dpc_pi_init_f64(&checked, cfg);
    if (status != DPC_OK)
    {
        return status;
    }
    pi->kp      = checked.kp;
    pi->ki_ts   = checked.ki_ts;
    pi->out_min = checked.out_min;
    pi->out_max = checked.out_max;
    pi->integ   = dpc_clamp_f64(pi->integ, dpc_min_f64(0.0, pi->out_min), dpc_max_f64(0.0, pi->out_max));
    pi->out     = dpc_clamp_f64(pi->out, pi->out_min, pi->out_max);
    return DPC_OK;
}

dpc_status_t dpc_pi_update_cfg_bumpless_f64(dpc_pi_f64_t *pi, const dpc_pi_cfg_f64_t *cfg, dpc_f64_t current_err)
{
    if ((pi == NULL) || !dpc_isfinite_f64(current_err))
    {
        return DPC_ERR_PARAM;
    }
    dpc_pi_f64_t       checked;
    const dpc_status_t status = dpc_pi_init_f64(&checked, cfg);
    if (status != DPC_OK)
    {
        return status;
    }
    const dpc_f64_t new_p  = checked.kp * current_err;
    const dpc_f64_t u_prev = dpc_isfinite_f64(pi->out)
                                 ? dpc_clamp_f64(pi->out, checked.out_min, checked.out_max)
                                 : dpc_clamp_f64(0.0, checked.out_min, checked.out_max);
    const dpc_f64_t target_integ = u_prev - new_p;
    if (!dpc_isfinite_f64(new_p) || !dpc_isfinite_f64(target_integ))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_f64_t integ_min = dpc_min_f64(0.0, checked.out_min);
    const dpc_f64_t integ_max = dpc_max_f64(0.0, checked.out_max);
    pi->kp                    = checked.kp;
    pi->ki_ts                 = checked.ki_ts;
    pi->out_min               = checked.out_min;
    pi->out_max               = checked.out_max;
    pi->integ                 = dpc_clamp_f64(target_integ, integ_min, integ_max);
    pi->out                   = dpc_clamp_f64(new_p + pi->integ, pi->out_min, pi->out_max);
    return DPC_OK;
}

void dpc_pi_reset_f64(dpc_pi_f64_t *pi, dpc_f64_t preset)
{
    DPC_ASSERT(pi != NULL);
    const dpc_f64_t finite_preset = dpc_isfinite_f64(preset) ? preset : 0.0;
    const dpc_f64_t output        = dpc_clamp_f64(finite_preset, pi->out_min, pi->out_max);
    pi->integ                     = output;
    pi->out                       = output;
    pi->is_saturated              = 0u;
}
dpc_status_t dpc_pi_adv_init_f64(dpc_pi_adv_f64_t *adv, const dpc_pi_cfg_f64_t *cfg,
                                 uint16_t mode, dpc_f64_t tracking)
{
    if (adv == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_pi_adv_f64_t empty = {0};
    *adv = empty;
    if ((dpc_isfinite_f64(tracking) == 0u) || (cfg == NULL))
    {
        return DPC_ERR_PARAM;
    }
    if ((mode > DPC_PI_AW_BACKCALC) || (tracking < 0.0) || (tracking > 1.0) ||
        (cfg->out_min < -1.0e6) || (cfg->out_max > 1.0e6))
    {
        return DPC_ERR_RANGE;
    }
    dpc_pi_f64_t base;
    const dpc_status_t status = dpc_pi_init_f64(&base, cfg);
    if (status != DPC_OK)
    {
        return status;
    }
    adv->kp = base.kp;
    adv->ki_ts = base.ki_ts;
    adv->tracking = tracking;
    adv->out_min = base.out_min;
    adv->out_max = base.out_max;
    adv->out = base.out;
    adv->mode = mode;
    return DPC_OK;
}

dpc_status_t dpc_pi_adv_update_cfg_f64(dpc_pi_adv_f64_t *adv, const dpc_pi_cfg_f64_t *cfg)
{
    if ((adv == NULL) || (cfg == NULL))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->out_min < -1.0e6) || (cfg->out_max > 1.0e6))
    {
        return DPC_ERR_RANGE;
    }
    dpc_pi_f64_t checked;
    const dpc_status_t status = dpc_pi_init_f64(&checked, cfg);
    if (status != DPC_OK)
    {
        return status;
    }
    adv->kp      = checked.kp;
    adv->ki_ts   = checked.ki_ts;
    adv->out_min = checked.out_min;
    adv->out_max = checked.out_max;
    adv->integ   = dpc_clamp_f64(adv->integ, dpc_min_f64(0.0, adv->out_min), dpc_max_f64(0.0, adv->out_max));
    adv->out     = dpc_clamp_f64(adv->out, adv->out_min, adv->out_max);
    return DPC_OK;
}

dpc_f64_t dpc_pi_adv_run_f64(dpc_pi_adv_f64_t *adv, dpc_f64_t error)
{
    const dpc_f64_t p = adv->kp * error;
    const dpc_f64_t candidate = adv->integ +
                                 (((adv->frozen != 0u) || (adv->track_pending != 0u)) ?
                                  0.0 : adv->ki_ts * error);
    adv->track_pending = 0u;
    const dpc_f64_t raw = p + candidate;
    if (!dpc_isfinite_f64(p) || !dpc_isfinite_f64(candidate) || !dpc_isfinite_f64(raw))
    {
        /* 中间量溢出时不污染积分状态，保持已有安全状态并限幅输出。 */
        const dpc_f64_t fallback = dpc_isfinite_f64(adv->out) ? adv->out : 0.0;
        adv->out                 = dpc_clamp_f64(fallback, adv->out_min, adv->out_max);
        return adv->out;
    }
    const dpc_f64_t applied = dpc_clamp_f64(raw, adv->out_min, adv->out_max);
    if (adv->frozen == 0u)
    {
        if (adv->mode == DPC_PI_AW_CLAMP)
        {
            adv->integ = dpc_clamp_f64(candidate, adv->out_min - p, adv->out_max - p);
        }
        else if (adv->mode == DPC_PI_AW_BACKCALC)
        {
            adv->integ = candidate + adv->tracking * (applied - raw);
        }
        else if (((raw >= adv->out_min) && (raw <= adv->out_max)) ||
                 ((raw > adv->out_max) && (error < 0.0)) ||
                 ((raw < adv->out_min) && (error > 0.0)))
        {
            adv->integ = candidate;
        }
    }
    adv->out = applied;
    return applied;
}

void dpc_pi_adv_track_f64(dpc_pi_adv_f64_t *adv, dpc_f64_t error, dpc_f64_t applied)
{
    const dpc_f64_t safe_applied = dpc_isfinite_f64(applied) ? applied : 0.0;
    const dpc_f64_t value        = dpc_clamp_f64(safe_applied, adv->out_min, adv->out_max);
    const dpc_f64_t p_term       = dpc_isfinite_f64(error) ? (adv->kp * error) : 0.0;
    const dpc_f64_t candidate    = value - p_term;
    if (dpc_isfinite_f64(candidate))
    {
        adv->integ = dpc_clamp_f64(candidate, dpc_min_f64(0.0, adv->out_min), dpc_max_f64(0.0, adv->out_max));
    }
    else
    {
        adv->integ = dpc_clamp_f64(value, dpc_min_f64(0.0, adv->out_min), dpc_max_f64(0.0, adv->out_max));
    }
    adv->out           = value;
    adv->track_pending = 1u;
}

dpc_status_t dpc_pi_adv_limits_f64(dpc_pi_adv_f64_t *adv, dpc_f64_t lower, dpc_f64_t upper)
{
    if (adv == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((dpc_isfinite_f64(lower) == 0u) || (dpc_isfinite_f64(upper) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((lower < -1.0e6) || (upper > 1.0e6) || (lower >= upper))
    {
        return DPC_ERR_RANGE;
    }
    adv->out_min = lower;
    adv->out_max = upper;
    adv->out = dpc_clamp_f64(adv->out, lower, upper);
    adv->integ = dpc_clamp_f64(adv->integ, lower, upper);
    return DPC_OK;
}

void dpc_pi_adv_freeze_f64(dpc_pi_adv_f64_t *adv, uint16_t frozen)
{
    adv->frozen = (frozen != 0u) ? 1u : 0u;
}
