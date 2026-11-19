/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_zcd_f32.h。 */
/** @file dpc_zcd_f64.h
 *  @brief 带滞回的连续样本符号过零检测。
 */
#ifndef DPC_ZCD_F64_H
#define DPC_ZCD_F64_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DPC_ZCD_NONE 0u
#define DPC_ZCD_RISING 1u
#define DPC_ZCD_FALLING 2u

/** 过零检测状态。 */
typedef struct
{
    dpc_f64_t hysteresis; /**< 对称滞回半宽 [输入单位]。 */
    int32_t   level;      /**< 上个确认的极性，-1、0（未知）、+1。 */
} dpc_zcd_f64_t;

#if !DPC_TARGET_CLA
/** @brief 设置滞回半宽，初始极性未知。
 *  @param[out] detector 实例，失败时清零。
 *  @param[in] hysteresis 正有限滞回半宽，范围 (0, 1e6]。
 *  @return 状态码。
 */
dpc_status_t dpc_zcd_init_f64(dpc_zcd_f64_t *detector, dpc_f64_t hysteresis);
#endif

/** @brief 每拍更新极性并返回 crossing 事件。
 *  @param[in,out] detector 独占实例。
 *  @param[in] sample 有限输入，与滞回阈值同单位。
 *  @return DPC_ZCD_RISING/FALLING 或 DPC_ZCD_NONE。初次确定极性不报事件。
 *  @note 快速环，无除法，允许 CLA。阈值内保持原状态。
 */
DPC_FORCE_INLINE uint32_t dpc_zcd_run_f64(dpc_zcd_f64_t *detector, dpc_f64_t sample)
{
    if (sample > detector->hysteresis)
    {
        const uint32_t rising = (uint32_t)((detector->level < 0) ? DPC_ZCD_RISING : DPC_ZCD_NONE);
        detector->level       = 1;
        return rising;
    }
    if (sample < -detector->hysteresis)
    {
        const uint32_t falling = (uint32_t)((detector->level > 0) ? DPC_ZCD_FALLING : DPC_ZCD_NONE);
        detector->level        = -1;
        return falling;
    }
    return DPC_ZCD_NONE;
}

#ifdef __cplusplus
}
#endif
#endif
