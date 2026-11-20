/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_phase_shift_f32.h。 */
/** @file dpc_phase_shift_f64.h
 *  @brief DAB 单移相 SPS 双桥相位命令，不直接控制硬件门极。
 */
#ifndef DPC_PHASE_SHIFT_F64_H
#define DPC_PHASE_SHIFT_F64_H
#include "L0/core/dpc_types.h"
#ifdef __cplusplus
extern "C" {
#endif

/** 两个 50% 占空比桥式方波相对位置，单位为开关周期。 */
typedef struct
{
    dpc_f64_t primary;   /**< 一次侧周期起点，固定为 0。 */
    dpc_f64_t secondary; /**< 二次侧相对起点 [0,1) 周期。 */
    dpc_f64_t duty;      /**< 两桥方波均为 0.5，死区由 BSP 保证。 */
    dpc_f64_t shift;     /**< 归一化有符号移相 [-0.25,0.25] 周期。 */
} dpc_phase_shift_out_f64_t;

/** @brief 根据正负功率移相请求生成周期位置。
 *  @param[in] shift 有界且有限的移相 [-0.25,0.25]。
 *  @param[out] out 完整覆盖的 50% 桥式方波命令。
 *  @note 非有限输入须由 L3/BSP 提前拒绝；此函数不生成门极波形或死区。
 */
DPC_FORCE_INLINE void dpc_phase_shift_run_f64(dpc_f64_t shift, dpc_phase_shift_out_f64_t *out)
{
    out->primary   = 0.0;
    out->secondary = (shift < 0.0) ? 1.0 + shift : shift;
    out->duty      = 0.5;
    out->shift     = shift;
}

/** @brief 带有限性与区间校验的 DAB SPS 移相命令。
 *  @param[in] shift 有符号移相 [-0.25, 0.25] 周期。
 *  @param[out] out 周期命令；失败时清零。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 *  @note 不包含硬件死区、门极互补或磁偏保护。
 */
dpc_status_t dpc_phase_shift_run_checked_f64(dpc_f64_t shift, dpc_phase_shift_out_f64_t *out);

#ifdef __cplusplus
}
#endif
#endif
