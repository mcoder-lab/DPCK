/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_pi_f32.c
 *  @brief 单精度并联 PI 的 CPU 初始化与复位。
 *  @details 连续域积分增益通过 Ki·Ts 转为单拍增益，快速路径无需乘采样周期。
 *  @par 参考文献
 *  K. J. Åström and T. Hägglund, Advanced PID Control, ISA, 2006.
 */
#include "L2/ctrl/controller/dpc_pi_f32.h"
#include "L0/core/dpc_finite.h"
#include "L1/math/dpc_basic_f32.h"

dpc_status_t dpc_pi_init_f32(dpc_pi_f32_t *pi, const dpc_pi_cfg_f32_t *cfg)
{
    if (pi == NULL)
    {
        return DPC_ERR_PARAM;
    }

    /* 写入全部成员，包括错误返回时的安全值。 */
    pi->kp           = 0.0f;
    pi->ki_ts        = 0.0f;
    pi->out_min      = 0.0f;
    pi->out_max      = 0.0f;
    pi->integ        = 0.0f;
    pi->out          = 0.0f;
    pi->is_saturated = 0u;

    if ((cfg == NULL) || !dpc_isfinite_f32(cfg->kp) || !dpc_isfinite_f32(cfg->ki) ||
        !dpc_isfinite_f32(cfg->ts) || !dpc_isfinite_f32(cfg->out_min) ||
        !dpc_isfinite_f32(cfg->out_max))
    {
        return DPC_ERR_PARAM;
    }

    if ((cfg->kp < 0.0f) || (cfg->ki < 0.0f) || (cfg->ts <= 0.0f) || (cfg->out_min >= cfg->out_max))
    {
        return DPC_ERR_RANGE;
    }

    /* 在乘法前判定上界；保守拒绝商舍入到的边界值。
     * 当 Ts ≤ 1 时，Ki·Ts 不会溢出，跳过初始化时的除法。
     */
    if ((cfg->ts > 1.0f) && (cfg->ki >= (FLT_MAX / cfg->ts)))
    {
        return DPC_ERR_RANGE;
    }

    pi->kp      = cfg->kp;
    pi->ki_ts   = cfg->ki * cfg->ts;
    pi->out_min = cfg->out_min;
    pi->out_max = cfg->out_max;
    /* 单极性输出限幅，积分状态从 0 开始；后续由抗饱和条件维持有界。 */
    pi->out = dpc_clamp_f32(0.0f, pi->out_min, pi->out_max);
    return DPC_OK;
}

void dpc_pi_reset_f32(dpc_pi_f32_t *pi, dpc_f32_t preset)
{
    DPC_ASSERT(pi != NULL);
    const dpc_f32_t finite_preset = dpc_isfinite_f32(preset) ? preset : 0.0f;
    const dpc_f32_t output        = dpc_clamp_f32(finite_preset, pi->out_min, pi->out_max);
    pi->integ                     = output;
    pi->out                       = output;
    pi->is_saturated              = 0u;
}
