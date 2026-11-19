/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_interleave_f32.h。 */
/** @file dpc_interleave_f64.h
 *  @brief 多路交错 PWM 的均匀周期相位分配，不含硬件门极配置。
 */
#ifndef DPC_INTERLEAVE_F64_H
#define DPC_INTERLEAVE_F64_H
#include "L0/core/dpc_types.h"
#ifdef __cplusplus
extern "C" {
#endif

/** 交错通道间隔由初始化预计算，调用中不做浮点除法。 */
typedef struct
{
    dpc_f64_t step;  /**< 相邻通道周期偏移 [0,1)。 */
    uint32_t  count; /**< 相数 [2,16]。 */
    uint32_t  ready; /**< 初始化成功。 */
} dpc_interleave_f64_t;

/** @brief 初始化 2..16 相的均匀交错，非法配置清零状态。 */
dpc_status_t dpc_interleave_init_f64(dpc_interleave_f64_t *interleave, uint32_t count);

/** @brief 生成某相的归一化上升沿位置。
 *  @param[in] interleave 有效配置，唯一写者已经初始化。
 *  @param[in] channel 通道索引 [0,count)。
 *  @param[in] base 基础相位 [0,1)，有限。
 *  @return 通道相位 [0,1)，只有一个乘法、加法和一次比较。
 *  @note BSP 应保持多 PWM 通道同步重装，并实现硬件死区。
 */
DPC_FORCE_INLINE dpc_f64_t dpc_interleave_phase_f64(const dpc_interleave_f64_t *interleave, uint32_t channel,
                                                    dpc_f64_t base)
{
    dpc_f64_t phase = base + (dpc_f64_t)channel * interleave->step;
    if (phase >= 1.0)
    {
        phase -= 1.0;
    }
    return phase;
}
#ifdef __cplusplus
}
#endif
#endif
