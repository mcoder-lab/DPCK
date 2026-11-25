/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_pi_q31.h
 *  @brief Q31 定点并联 PI 控制器（64 位累加、条件积分抗饱和、零 FPU 依赖）。
 *  @details 通过 shift 缩放支持大于 1.0 的工程增益：有效比例增益 = (kp_q31 / 2^31) * 2^kp_shift，
 *           有效单拍积分增益 = (ki_ts_q31 / 2^31) * 2^ki_shift。
 */
#ifndef DPC_PI_Q31_H
#define DPC_PI_Q31_H

#include "L1/math/dpc_qmath.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Q31 定点 PI 配置。 */
typedef struct
{
    dpc_q31_t kp_q31;       /**< 归一化比例增益 [0, DPC_Q31_MAX]。 */
    dpc_q31_t ki_ts_q31;    /**< 归一化单拍积分增益 [0, DPC_Q31_MAX]。 */
    uint16_t  kp_shift;     /**< 比例左移缩放位宽 [0, 15]。 */
    uint16_t  ki_shift;     /**< 积分左移缩放位宽 [0, 15]。 */
    dpc_q31_t out_min;      /**< 输出下限 Q31，必须严格小于 out_max。 */
    dpc_q31_t out_max;      /**< 输出上限 Q31。 */
} dpc_pi_cfg_q31_t;

/** Q31 定点 PI 实例状态。 */
typedef struct
{
    dpc_q31_t kp_q31;       /**< 归一化比例增益。 */
    dpc_q31_t ki_ts_q31;    /**< 归一化单拍积分增益。 */
    uint16_t  kp_shift;     /**< 比例缩放移位 [0, 15]。 */
    uint16_t  ki_shift;     /**< 积分缩放移位 [0, 15]。 */
    dpc_q31_t out_min;      /**< 输出下限 Q31。 */
    dpc_q31_t out_max;      /**< 输出上限 Q31。 */
    dpc_q31_t integ;        /**< 积分器状态 Q31。 */
    dpc_q31_t out;          /**< 最近输出 Q31。 */
    uint32_t  is_saturated; /**< 饱和标志，饱和为 1，否则 0。 */
} dpc_pi_q31_t;

/** @brief 初始化 Q31 PI 控制器，失败清零实例。
 *  @param[out] pi 实例指针。
 *  @param[in] cfg 增益与限幅配置。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_pi_init_q31(dpc_pi_q31_t *pi, const dpc_pi_cfg_q31_t *cfg);

/** @brief 在线更新 Q31 PI 增益与输出限幅，保持积分状态连续（不重算积分）。
 *  @param[in,out] pi 已初始化实例；失败时保持原配置和状态不变。
 *  @param[in] cfg 新配置。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 *  @note 零误差时输出无跳变；非零误差下调整比例增益时输出会随比例项差值变化。
 */
dpc_status_t dpc_pi_update_cfg_q31(dpc_pi_q31_t *pi, const dpc_pi_cfg_q31_t *cfg);

/** @brief 预置 Q31 PI 积分与输出状态。
 *  @param[in,out] pi 已初始化实例。
 *  @param[in] preset 预置输出 Q31。
 */
void dpc_pi_reset_q31(dpc_pi_q31_t *pi, dpc_q31_t preset);

/** @brief 执行一拍 Q31 并联 PI 与条件积分抗饱和（零浮点、2 的幂单步缩放）。
 *  @param[in,out] pi 已初始化实例，非空。
 *  @param[in] err 误差 Q31（参考减反馈）。
 *  @return 饱和限幅后的控制输出 Q31。
 */
DPC_FORCE_INLINE dpc_q31_t dpc_pi_run_q31(dpc_pi_q31_t *pi, dpc_q31_t err)
{
    DPC_ASSERT(pi != NULL);
    /* 直接按 2^(31 - shift) 一步缩减，保留全部 shift 位有效小数精度，避免先除 2^31 再左移产生的低位死区。 */
    const uint32_t p_rshift = 31u - (uint32_t)pi->kp_shift;
    const uint32_t i_rshift = 31u - (uint32_t)pi->ki_shift;
    const int64_t  p_div    = (int64_t)1 << p_rshift;
    const int64_t  i_div    = (int64_t)1 << i_rshift;
    const int64_t  p_prod   = (int64_t)pi->kp_q31 * (int64_t)err;
    const int64_t  i_prod   = (int64_t)pi->ki_ts_q31 * (int64_t)err;
    const int64_t  p_term   = p_prod / p_div;
    const int64_t  i_delta  = i_prod / i_div;
    const int64_t integ64 = (int64_t)pi->integ + i_delta;
    const int64_t raw     = p_term + integ64;

    dpc_q31_t output    = dpc_sat_q31(raw);
    uint32_t  saturated = 0u;
    if (raw > (int64_t)pi->out_max)
    {
        output    = pi->out_max;
        saturated = 1u;
        if (err < 0)
        {
            pi->integ = dpc_sat_q31(integ64);
        }
    }
    else if (raw < (int64_t)pi->out_min)
    {
        output    = pi->out_min;
        saturated = 1u;
        if (err > 0)
        {
            pi->integ = dpc_sat_q31(integ64);
        }
    }
    else
    {
        pi->integ = dpc_sat_q31(integ64);
    }

    pi->out          = output;
    pi->is_saturated = saturated;
    return output;
}

#ifdef __cplusplus
}
#endif
#endif
