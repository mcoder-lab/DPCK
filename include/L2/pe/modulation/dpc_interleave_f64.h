/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_interleave_f32.h。 */
/** @file dpc_interleave_f64.h
 *  @brief 多路交错 PWM 的均匀周期相位分配与动态切相，不含硬件门极配置。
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
    uint32_t  count; /**< 活动相数，init 为 [2,16]，切相后为 [1,16]。 */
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

/** @brief 切相或加相时重算均匀相位间隔（支持切至 1 相）。
 *  @param[in,out] interleave 已初始化独占实例。
 *  @param[in] count 新活动相数，范围 [1, 16]。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_STATE / DPC_ERR_RANGE。
 *  @note 含一次除法；切相瞬间多通道相位同步重装由 BSP 保证。
 */
dpc_status_t dpc_interleave_set_count_f64(dpc_interleave_f64_t *interleave, uint32_t count);

/** @brief 带通道与基础相位校验的单相交错相位查询。
 *  @param[in] interleave 已初始化实例。
 *  @param[in] channel 通道索引 [0, count)。
 *  @param[in] base 基础相位 [0, 1)，有限。
 *  @param[out] phase_out 通道相位 [0, 1)，失败清零。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_STATE / DPC_ERR_RANGE。
 */
dpc_status_t dpc_interleave_phase_checked_f64(const dpc_interleave_f64_t *interleave, uint32_t channel, dpc_f64_t base,
                                              dpc_f64_t *phase_out);

/** @brief 一次性生成全部活动通道的均匀交错相位。
 *  @param[in] interleave 已初始化实例。
 *  @param[in] base 基础相位 [0, 1)，有限。
 *  @param[out] phases 输出数组，长度至少为 capacity；失败时前 capacity 项清零。
 *  @param[in] capacity 输出数组容量，必须 ≥ count。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_STATE / DPC_ERR_RANGE。
 */
dpc_status_t dpc_interleave_run_f64(const dpc_interleave_f64_t *interleave, dpc_f64_t base, dpc_f64_t *phases,
                                    uint32_t capacity);

#ifdef __cplusplus
}
#endif
#endif
