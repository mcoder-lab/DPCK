/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_integrator_f32.h。 */
/** @file dpc_integrator_f64.h
 *  @brief 预计算欧拉/梯形积分与有界角度回绕。
 */
#ifndef DPC_INTEGRATOR_F64_H
#define DPC_INTEGRATOR_F64_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DPC_INTEGRATOR_EULER 0u
#define DPC_INTEGRATOR_TUSTIN 1u
#define DPC_INTEGRATOR_SAT 0u
#define DPC_INTEGRATOR_WRAP 1u

typedef struct
{
    dpc_f64_t ts;       /**< 周期 [s]。 */
    dpc_f64_t min;      /**< 输出下界。 */
    dpc_f64_t max;      /**< 输出上界。 */
    dpc_f64_t state;    /**< 累计输出。 */
    dpc_f64_t previous; /**< 前一输入。 */
    uint16_t  method;   /**< 积分离散方法。 */
    uint16_t  mode;     /**< 饱和或角度回绕。 */
} dpc_integrator_f64_t;

/** @brief 初始化有界积分器。
 *  @param[out] integrator 实例，失败归零。
 *  @param[in] ts 正有限周期 [s]。
 *  @param[in] lower 有限输出下界。
 *  @param[in] upper 有限输出上界，严格大于 lower。
 *  @param[in] method EULER 或 TUSTIN。
 *  @param[in] mode SAT 或 WRAP。
 *  @return DPC_OK、DPC_ERR_PARAM 或 DPC_ERR_RANGE。
 *  @note CPU 初始化，WRAP 由调用方保证单步增量小于一个区间长度。
 */
dpc_status_t dpc_integrator_init_f64(dpc_integrator_f64_t *integrator,
                                      dpc_f64_t ts, dpc_f64_t lower, dpc_f64_t upper,
                                      uint16_t method, uint16_t mode);

/** @brief 一拍积分，恒定工作量。
 *  @param[in,out] integrator 已初始化独占实例。
 *  @param[in] input 有限输入且增量可表示。
 *  @return 限幅或回绕后的积分输出。
 */
dpc_f64_t dpc_integrator_run_f64(dpc_integrator_f64_t *integrator, dpc_f64_t input);

/** @brief 清除历史并写入安全初始状态。
 *  @param[in,out] integrator 有效实例。
 *  @param[in] state 有限且位于配置区间。
 */
void dpc_integrator_reset_f64(dpc_integrator_f64_t *integrator, dpc_f64_t state);

#ifdef __cplusplus
}
#endif
#endif
