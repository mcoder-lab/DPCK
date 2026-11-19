/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_deadtime_comp_f32.h
 *  @brief 带过零过渡区的桥臂死区补偿。
 */
#ifndef DPC_DEADTIME_COMP_F32_H
#define DPC_DEADTIME_COMP_F32_H

#include "L1/math/dpc_basic_f32.h"

#ifdef __cplusplus
extern "C"
{
#endif

    /** 死区补偿的只读离散系数。 */
    typedef struct
    {
        dpc_f32_t amount;   /**< 单边补偿占空比 [-]，范围 [0, 0.1]。 */
        dpc_f32_t inv_band; /**< 电流过零过渡半宽的倒数 [1/A]。 */
    } dpc_deadtime_comp_f32_t;

#if !DPC_TARGET_CLA
    /** @brief 配置每拍补偿量及电流过零过渡区。
 *  @param[out] comp 实例，失败清零。
 *  @param[in] fraction 死区时间与 PWM 周期之比 [-]，范围 [0, 0.1]。
 *  @param[in] band 过渡半宽 [A]，范围 [1e-6, 1e6]。
 *  @return 状态码。
 *  @note 初始化。
 */
    dpc_status_t dpc_deadtime_comp_init_f32(dpc_deadtime_comp_f32_t *comp, dpc_f32_t fraction,
                                            dpc_f32_t band);
#endif

    /** @brief 根据电流方向修正单相占空比。
 *  @param[in] comp 已初始化实例。
 *  @param[in] duty 有限占空比 [-]，范围 [0, 1]。
 *  @param[in] current 正值为逆变器流向负载的相电流 [A]，有限，幅值 ≤ 1e6。
 *  @param[in] guard 最小占空比 [-]，范围 [0, 0.5)。
 *  @return 修正后的占空比 [-]。
 *  @note 快速环，可重入、CLA 可用。
 */
    DPC_FORCE_INLINE dpc_f32_t dpc_deadtime_comp_run_f32(const dpc_deadtime_comp_f32_t *comp,
                                                         dpc_f32_t duty, dpc_f32_t current,
                                                         dpc_f32_t guard)
    {
        /* 过零采用斜坡而非符号跳变，抑制噪声引起的高频换向。 */
        const dpc_f32_t direction = dpc_clamp_f32(current * comp->inv_band, -1.0f, 1.0f);
        return dpc_clamp_f32(duty + comp->amount * direction, guard, 1.0f - guard);
    }

#ifdef __cplusplus
}
#endif
#endif
