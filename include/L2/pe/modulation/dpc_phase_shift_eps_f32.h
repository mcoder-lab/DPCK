/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_phase_shift_eps_f32.h
 *  @brief DAB 扩展移相 EPS 四桥臂周期起点，不负责死区或 PWM 更新。
 */
#ifndef DPC_PHASE_SHIFT_EPS_F32_H
#define DPC_PHASE_SHIFT_EPS_F32_H
#include "L0/core/dpc_types.h"
#ifdef __cplusplus
extern "C" {
#endif

/** 四个 50% 占空比桥臂起点，二次桥差分电压具有可控零矢量区间。 */
typedef struct
{
    dpc_f32_t primary_a;   /**< 一次侧桥臂 A 上升沿，固定 0 周期。 */
    dpc_f32_t primary_b;   /**< 一次侧桥臂 B 上升沿，固定 0.5 周期。 */
    dpc_f32_t secondary_a; /**< 二次侧 A 上升沿 [0,1) 周期。 */
    dpc_f32_t secondary_b; /**< 二次侧 B 上升沿 [0,1) 周期。 */
    dpc_f32_t outer;       /**< 桥间有符号外移相 [-0.25,0.25] 周期。 */
    dpc_f32_t inner;       /**< 二次桥对称内移相 [0,0.2] 周期。 */
    dpc_f32_t duty;        /**< 所有桥臂均固定 0.5。 */
} dpc_phase_shift_eps_out_f32_t;

/** @brief 输出四个桥臂逻辑方波的起点。
 *  @param[in] outer 有符号外移相 [-0.25,0.25] 周期。
 *  @param[in] inner 二次桥对称内移相 [0,0.2] 周期。
 *  @param[out] out 归一化的桥臂起点。
 *  @note 仅允许有限有界输入；inner=0 完全退化成 SPS。
 *        调制无 ZVS 确保、伏秒平衡检测或真实桥臂互锁。
 */
DPC_FORCE_INLINE void dpc_phase_shift_eps_run_f32(dpc_f32_t outer, dpc_f32_t inner, dpc_phase_shift_eps_out_f32_t *out)
{
    dpc_f32_t a = outer + inner;
    dpc_f32_t b = outer + 0.5f - inner;
    if (a < 0.0f)
    {
        a += 1.0f;
    }
    if (b < 0.0f)
    {
        b += 1.0f;
    }
    if (a >= 1.0f)
    {
        a -= 1.0f;
    }
    if (b >= 1.0f)
    {
        b -= 1.0f;
    }
    out->primary_a   = 0.0f;
    out->primary_b   = 0.5f;
    out->secondary_a = a;
    out->secondary_b = b;
    out->outer       = outer;
    out->inner       = inner;
    out->duty        = 0.5f;
}

/** @brief 带有限性与范围校验的 DAB EPS 四桥臂移相命令。
 *  @param[in] outer 外移相 [-0.25, 0.25] 周期。
 *  @param[in] inner 二次桥内移相 [0, 0.2] 周期。
 *  @param[out] out 桥臂周期起点；失败时清零。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 *  @note 不包含硬件死区、同步装载或 ZVS 验证。
 */
dpc_status_t dpc_phase_shift_eps_run_checked_f32(dpc_f32_t outer, dpc_f32_t inner,
                                                 dpc_phase_shift_eps_out_f32_t *out);

#ifdef __cplusplus
}
#endif
#endif
