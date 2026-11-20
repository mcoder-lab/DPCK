/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_deadtime_comp_f32.h。 */
/** @file dpc_deadtime_comp_f64.h
 *  @brief 带过零过渡区的单相/三相桥臂死区补偿。
 */
#ifndef DPC_DEADTIME_COMP_F64_H
#define DPC_DEADTIME_COMP_F64_H

#include "L1/math/dpc_basic_f64.h"
#include "L1/dsp/dpc_transform_f64.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 死区补偿的只读离散系数。 */
typedef struct
{
    dpc_f64_t amount;   /**< 单边补偿占空比 [-]，范围 [0, 0.1]。 */
    dpc_f64_t inv_band; /**< 电流过零过渡半宽的倒数 [1/A]。 */
} dpc_deadtime_comp_f64_t;

#if !DPC_TARGET_CLA
/** @brief 配置每拍补偿量及电流过零过渡区。
 *  @param[out] comp 实例，失败清零。
 *  @param[in] fraction 死区时间与 PWM 周期之比 [-]，范围 [0, 0.1]。
 *  @param[in] band 过渡半宽 [A]，范围 [1e-6, 1e6]。
 *  @return 状态码。
 *  @note 初始化。
 */
dpc_status_t dpc_deadtime_comp_init_f64(dpc_deadtime_comp_f64_t *comp, dpc_f64_t fraction, dpc_f64_t band);
#endif

/** @brief 根据电流方向修正单相占空比。
 *  @param[in] comp 已初始化实例。
 *  @param[in] duty 有限占空比 [-]，范围 [0, 1]。
 *  @param[in] current 正值为逆变器流向负载的相电流 [A]，有限，幅值 ≤ 1e6。
 *  @param[in] guard 最小占空比 [-]，范围 [0, 0.5)。
 *  @return 修正后的占空比 [-]。
 *  @note 快速环，可重入、CLA 可用。
 */
DPC_FORCE_INLINE dpc_f64_t dpc_deadtime_comp_run_f64(const dpc_deadtime_comp_f64_t *comp, dpc_f64_t duty,
                                                     dpc_f64_t current, dpc_f64_t guard)
{
    /* 过零采用斜坡而非符号跳变，抑制噪声引起的高频换向。 */
    const dpc_f64_t direction = dpc_clamp_f64(current * comp->inv_band, -1.0, 1.0);
    return dpc_clamp_f64(duty + comp->amount * direction, guard, 1.0 - guard);
}

#if !DPC_TARGET_CLA
/** @brief 带输入与实例状态校验的单相死区补偿。
 *  @param[in] comp 已初始化实例。
 *  @param[in] duty 占空比 [-]，有限且范围 [0, 1]。
 *  @param[in] current 相电流 [A]，有限且幅值 ≤ 1e6。
 *  @param[in] guard 最小占空比 [-]，有限且范围 [0, 0.5)。
 *  @param[out] out 补偿后占空比 [-]，失败置 0.5。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_STATE / DPC_ERR_RANGE。
 *  @note CPU 路径，不替代硬件死区发生器。
 */
dpc_status_t dpc_deadtime_comp_run_checked_f64(const dpc_deadtime_comp_f64_t *comp, dpc_f64_t duty,
                                               dpc_f64_t current, dpc_f64_t guard, dpc_f64_t *out);

/** @brief 带输入校验的三相死区补偿。
 *  @param[in] comp 已初始化实例。
 *  @param[in] duty 三相占空比 [-]，每相有限且范围 [0, 1]。
 *  @param[in] current 三相电流 [A]，每相有限且幅值 ≤ 1e6。
 *  @param[in] guard 最小占空比 [-]，有限且范围 [0, 0.5)。
 *  @param[out] out 补偿后三相占空比 [-]，失败置 {0.5, 0.5, 0.5}。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_STATE / DPC_ERR_RANGE。
 *  @note CPU 路径，固定 O(1) 执行。
 */
dpc_status_t dpc_deadtime_comp_run3_f64(const dpc_deadtime_comp_f64_t *comp, const dpc_abc_f64_t *duty,
                                        const dpc_abc_f64_t *current, dpc_f64_t guard, dpc_abc_f64_t *out);
#endif

#ifdef __cplusplus
}
#endif
#endif
