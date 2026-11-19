/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_rms_f32.h。 */
/** @file dpc_rms_f64.h
 *  @brief 双精度平方均值指数估计；平方根在慢速读取时计算。
 */
#ifndef DPC_RMS_F64_H
#define DPC_RMS_F64_H

#include "L1/dsp/dpc_lpf1_f64.h"
#include "L0/core/dpc_math_backend_f64.h"

#ifdef __cplusplus
extern "C" {
#endif

/** RMS 状态，内部以平方输入单位存储均值。 */
typedef struct
{
    dpc_lpf1_f64_t square; /**< 平方信号的低通状态。 */
} dpc_rms_f64_t;

#if !DPC_TARGET_CLA
/** @brief 用后向欧拉配置指数平方均值。
 *  @param[out] rms 实例；失败后状态清零。
 *  @param[in] ts 采样周期 [s]，正有限。
 *  @param[in] tau 平滑时间常数 [s]，正有限；不是固定整周期 RMS。
 *  @return 状态码。
 *  @note 初始化/后台，可重入。
 */
dpc_status_t dpc_rms_init_f64(dpc_rms_f64_t *rms, dpc_f64_t ts, dpc_f64_t tau);

/** @brief 读取当前 RMS（平方根只在调用读取函数时执行）。
 *  @param[in] rms 有效且由调用方同步的实例。
 *  @return RMS [输入单位]，非负。
 *  @note 慢速/后台执行，不要求在 CLA 上调用。
 */
dpc_f64_t dpc_rms_value_f64(const dpc_rms_f64_t *rms);
#endif

/** @brief 更新单拍平方值，不求平方根。
 *  @param[in,out] rms 已初始化的独占实例。
 *  @param[in] input 有限样本，绝对值不大于 1e6；乘积必须可表示。
 *  @note 快速环，无除法及动态分配，仅 CPU 双精度执行。
 */
DPC_FORCE_INLINE void dpc_rms_update_f64(dpc_rms_f64_t *rms, dpc_f64_t input)
{
    (void)dpc_lpf1_run_f64(&rms->square, input * input);
}

#ifdef __cplusplus
}
#endif
#endif
