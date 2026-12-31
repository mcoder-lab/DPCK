/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file    dpc_cla_buck_cvcc_f32.h
 * @brief   供 TI C28x CLA1 任务链接的多相 CV/CC 可编程同步 Buck 快环入口。
 */
#ifndef DPC_CLA_BUCK_CVCC_F32_H
#define DPC_CLA_BUCK_CVCC_F32_H

#include "L3/app/power/dcdc/dpc_buck_cvcc_f32.h"

#ifdef __cplusplus
extern "C" {
#endif

#if DPC_TARGET_CLA
/**
 * @brief 在 CLA1 上执行一拍多相 CV/CC 可编程同步 Buck 闭环控制。
 * @param[in,out] psu           CLA1 独占的有效控制器实例。
 * @param[in]     in            本拍采样与目标输入（in->vout 用于快环保护）。
 * @param[in]     vout_feedback 电压外环调节与预偏置使用的输出电压反馈 [V]。
 * @param[out]    out           本拍控制占空比与状态结果。
 * @note CLA1 快速任务调用，常数时间，零 RTS 库依赖。
 */
void dpc_cla_buck_cvcc_fast_step_f32(dpc_buck_cvcc_f32_t *psu, const dpc_buck_cvcc_in_f32_t *in,
                                     dpc_f32_t vout_feedback, dpc_buck_cvcc_out_f32_t *out);
#endif

#ifdef __cplusplus
}
#endif

#endif /* DPC_CLA_BUCK_CVCC_F32_H */
