/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_svpwm_f32.h。 */
/** @file dpc_svpwm_f64.h
 *  @brief 三相两电平零序注入与扇区矢量时间空间矢量调制。
 */
#ifndef DPC_SVPWM_F64_H
#define DPC_SVPWM_F64_H

#include "L1/math/dpc_basic_f64.h"
#include "L1/dsp/dpc_transform_f64.h"

#ifdef __cplusplus
extern "C" {
#endif

/** SVPWM 零序模式：七段居中、五段底钳位、五段顶钳位。 */
#define DPC_SVPWM_MODE_7SEG 0u
#define DPC_SVPWM_MODE_5SEG_MIN 1u
#define DPC_SVPWM_MODE_5SEG_MAX 2u

/** @brief 使用 min/max 零序注入生成三相占空比。
 *  @param[in] request 以 Vdc 归一化的 αβ 命令 [-]，线性区模长 ≤ 1/√3。
 *  @param[in] guard 每桥臂的最小占空比 [-]，范围 [0, 0.5)。
 *  @param[out] duty A/B/C 相占空比 [-]，均位于 [guard, 1-guard]。
 *  @note 快速环，可重入、CLA 可用。
 */
DPC_FORCE_INLINE void dpc_svpwm_run_f64(const dpc_ab_f64_t *request, dpc_f64_t guard, dpc_abc_f64_t *duty)
{
    DPC_ASSERT((request != NULL) && (duty != NULL));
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

#if !DPC_TARGET_CLA

/** 六扇区 SVPWM 占空比、矢量作用时间及过调制指示。 */
typedef struct
{
    dpc_abc_f64_t duty;    /**< A/B/C 相占空比 [-]，范围 [guard, 1-guard]。 */
    dpc_f64_t     t1;      /**< 首相邻有效矢量归一化作用时间 [-]，范围 [0, 1]。 */
    dpc_f64_t     t2;      /**< 次相邻有效矢量归一化作用时间 [-]，范围 [0, 1]。 */
    dpc_f64_t     t0;      /**< 零矢量总归一化作用时间 [-]，范围 [0, 1]。 */
    uint16_t      sector;  /**< 空间矢量扇区号，范围 1..6。 */
    uint16_t      overmod; /**< 原始 t1+t2 超过 1 并按比例缩放时为 1，其余为 0。 */
} dpc_svpwm_sector_out_f64_t;

/** @brief 带参数校验的七段/五段零序注入 SVPWM。
 *  @param[in] request 以 Vdc 归一化的 αβ 命令 [-]，有限且 |alpha|,|beta| ≤ 2。
 *  @param[in] guard 最小占空比 [-]，有限且范围 [0, 0.5)。
 *  @param[in] mode DPC_SVPWM_MODE_7SEG / _5SEG_MIN / _5SEG_MAX。
 *  @param[out] duty 三相占空比 [-]，失败时置中点 0.5。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 *  @note CPU 路径，固定 O(1) 运算；不替代硬件死区与桥臂互锁。
 */
dpc_status_t dpc_svpwm_run_checked_f64(const dpc_ab_f64_t *request, dpc_f64_t guard, uint16_t mode,
                                       dpc_abc_f64_t *duty);

/** @brief 传统六扇区七段式 SVPWM，同时输出扇区号与矢量作用时间。
 *  @param[in] request 以 Vdc 归一化的 αβ 命令 [-]，有限且 |alpha|,|beta| ≤ 2。
 *  @param[in] guard 最小占空比 [-]，有限且范围 [0, 0.5)。
 *  @param[out] out 扇区、t1/t2/t0 与三相占空比；失败时置安全零矢量状态。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 *  @note 线性区内与七段 min-max 零序注入占空比等价；超六边形边界时按比例缩放。
 */
dpc_status_t dpc_svpwm_sector_f64(const dpc_ab_f64_t *request, dpc_f64_t guard,
                                  dpc_svpwm_sector_out_f64_t *out);

#endif

#ifdef __cplusplus
}
#endif
#endif
