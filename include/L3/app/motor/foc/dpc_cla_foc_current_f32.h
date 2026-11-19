/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_cla_foc_current_f32.h
 *  @brief 供 CLA 任务链接的 FOC 电流环入口。
 */
#ifndef DPC_CLA_FOC_CURRENT_F32_H
#define DPC_CLA_FOC_CURRENT_F32_H

#include "L3/app/motor/foc/dpc_foc_current_f32.h"

#ifdef __cplusplus
extern "C"
{
#endif

#if DPC_TARGET_CLA
    /** @brief 在 CLA1 上执行共享 FOC 电流环。
 *  @param[in,out] loop CLA 独占的有效状态。
 *  @param[in] in 已由 BSP 校验并发布的物理量。
 *  @param[out] out 电流环结果。
 *  @note CLA 快速任务，可重入。
 */
    void dpc_cla_foc_current_run_f32(dpc_foc_current_f32_t *         loop,
                                     const dpc_foc_current_in_f32_t *in,
                                     dpc_foc_current_out_f32_t *     out);
#endif

#ifdef __cplusplus
}
#endif
#endif
