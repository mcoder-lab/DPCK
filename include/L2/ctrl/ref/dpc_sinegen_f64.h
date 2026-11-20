/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_sinegen_f32.h。 */
/** @file dpc_sinegen_f64.h
 *  @brief 连续相位正弦参考，角度步长在初始化时预计算。
 */
#ifndef DPC_SINEGEN_F64_H
#define DPC_SINEGEN_F64_H
#include "L0/core/dpc_types.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct
{
    dpc_f64_t phase;     /**< 相位 [0,2π)，单位 rad。 */
    dpc_f64_t increment; /**< 每拍相位增量 [rad]，[-π,π]。 */
    dpc_f64_t amplitude; /**< 非负振幅，范围 [0,1e6]。 */
    dpc_f64_t offset;    /**< 直流偏移，范围 [-1e6,1e6]。 */
} dpc_sinegen_f64_t;

/** @brief 初始化正弦参考，失败清零。
 *  @param[out] gen 独占发生器。
 *  @param[in] frequency 有限频率 [Hz]，|frequency*ts|≤0.5。
 *  @param[in] ts 正采样周期 [s]，范围 [1e-6,1]。
 *  @param[in] amplitude 非负有限幅值≤1e6。
 *  @param[in] offset 有限直流偏移，幅值≤1e6。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_sinegen_init_f64(dpc_sinegen_f64_t *gen, dpc_f64_t frequency,
                                   dpc_f64_t ts, dpc_f64_t amplitude, dpc_f64_t offset);

/** @brief 复位到给定周期内相位。
 *  @param[in,out] gen 有效状态。
 *  @param[in] phase 有限相位 [0,2π) rad。
 *  @return DPC_OK 或 DPC_ERR_RANGE。
 */
dpc_status_t dpc_sinegen_reset_f64(dpc_sinegen_f64_t *gen, dpc_f64_t phase);

/** @brief 当前相位输出正弦，并更新下一相位。
 *  @param[in,out] gen 有效独占状态。
 *  @return 正弦输出，下一调用相位连续。
 *  @note 调用 L1 trig 后端，属于 CPU 有界计算，须实测实时预算。
 */
dpc_f64_t dpc_sinegen_run_f64(dpc_sinegen_f64_t *gen);
#ifdef __cplusplus
}
#endif
#endif
