/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_dpwm_f32.h。 */
/** @file dpc_dpwm_f64.h
 *  @brief 三相两电平不连续脉宽调制（DPWMMIN/MAX 及 DPWM0..3）。
 */
#ifndef DPC_DPWM_F64_H
#define DPC_DPWM_F64_H

#include "L1/math/dpc_basic_f64.h"
#include "L1/dsp/dpc_transform_f64.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 六种不连续 PWM 钳位模式。 */
#define DPC_DPWM_MIN 0u
#define DPC_DPWM_MAX 1u
#define DPC_DPWM_0 2u
#define DPC_DPWM_1 3u
#define DPC_DPWM_2 4u
#define DPC_DPWM_3 5u

/** DPWM 输出占空比与钳位桥臂指示。 */
typedef struct
{
    dpc_abc_f64_t duty;          /**< A/B/C 相占空比 [-]，范围 [guard, 1-guard]。 */
    uint16_t      clamp_high;    /**< 钳位至 1-guard 时为 1，钳位至 guard 时为 0。 */
    uint16_t      clamped_phase; /**< 被钳位桥臂索引：0=A，1=B，2=C。 */
} dpc_dpwm_out_f64_t;

/** @brief 执行三相不连续脉宽调制，保持线电压并使一相停止开关。
 *  @param[in] request Vdc 归一化 αβ 指令 [-]，有限且 |alpha|,|beta| ≤ 2。
 *  @param[in] guard 最小占空比 [-]，有限且范围 [0, 0.5)。
 *  @param[in] mode DPC_DPWM_MIN / _MAX / _0 / _1 / _2 / _3。
 *  @param[out] out 占空比及钳位信息，失败时置中性值 {0.5, 0.5, 0.5}。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 *  @note 纯代数实现，无运行期三角函数与除法；死区和自举电容刷新限制由 BSP 评估。
 */
dpc_status_t dpc_dpwm_run_f64(const dpc_ab_f64_t *request, dpc_f64_t guard, uint16_t mode, dpc_dpwm_out_f64_t *out);

#ifdef __cplusplus
}
#endif
#endif
