/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_svpwm_f32.h。 */
/** @file dpc_svpwm_f64.h
 *  @brief 三相两电平最小最大值零序注入调制。
 */
#ifndef DPC_SVPWM_F64_H
#define DPC_SVPWM_F64_H

#include "L1/math/dpc_basic_f64.h"
#include "L1/dsp/dpc_transform_f64.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @brief 使用 min/max 零序注入生成三相占空比。
 *  @param[in] request 以 Vdc 归一化的 αβ 命令 [-]，线性区模长 ≤ 1/√3。
 *  @param[in] guard 每桥臂的最小占空比 [-]，范围 [0, 0.5)。
 *  @param[out] duty A/B/C 相占空比 [-]，均位于 [guard, 1-guard]。
 *  @note 快速环，可重入、CLA 可用。
 */
DPC_FORCE_INLINE void dpc_svpwm_run_f64(const dpc_ab_f64_t *request, dpc_f64_t guard, dpc_abc_f64_t *duty)
{
    dpc_abc_f64_t phase;
    dpc_clarke_inv_f64(request, &phase);
    dpc_f64_t low  = (phase.a < phase.b) ? phase.a : phase.b;
    dpc_f64_t high = (phase.a > phase.b) ? phase.a : phase.b;
    low            = (phase.c < low) ? phase.c : low;
    high           = (phase.c > high) ? phase.c : high;
    /* 注入共同零序使三相请求在母线范围内居中，保持线电压。 */
    const dpc_f64_t offset = 0.5 - 0.5 * (low + high);
    const dpc_f64_t upper  = 1.0 - guard;
    duty->a                = dpc_clamp_f64(phase.a + offset, guard, upper);
    duty->b                = dpc_clamp_f64(phase.b + offset, guard, upper);
    duty->c                = dpc_clamp_f64(phase.c + offset, guard, upper);
}

#ifdef __cplusplus
}
#endif
#endif
