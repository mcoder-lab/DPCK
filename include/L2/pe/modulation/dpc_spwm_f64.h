/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_spwm_f32.h。 */
/** @file dpc_spwm_f64.h
 *  @brief 单相双极性/单极性与三相归一化正弦脉宽调制（SPWM）。
 */
#ifndef DPC_SPWM_F64_H
#define DPC_SPWM_F64_H

#include "L1/math/dpc_basic_f64.h"
#include "L1/dsp/dpc_transform_f64.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 单相 SPWM 模式：双极性互补与半周单极性调制。 */
#define DPC_SPWM_BIPOLAR 0u
#define DPC_SPWM_UNIPOLAR 1u

/** 单相全桥双桥臂归一化占空比输出。 */
typedef struct
{
    dpc_f64_t leg_a; /**< A 桥臂归一化占空比 [-]，范围 [guard, 1-guard]。 */
    dpc_f64_t leg_b; /**< B 桥臂归一化占空比 [-]，范围 [guard, 1-guard]。 */
} dpc_spwm_1ph_out_f64_t;

/** @brief 单相 SPWM 占空比生成。
 *  @param[in] mod 归一化调制指令 [-]，有限且 |mod| ≤ 2，内部限幅至 [-1, 1]。
 *  @param[in] guard 最小占空比 [-]，有限且范围 [0, 0.5)。
 *  @param[in] mode DPC_SPWM_BIPOLAR 或 DPC_SPWM_UNIPOLAR。
 *  @param[out] out 双桥臂占空比，失败时置安全中性值 {0.5, 0.5}。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 *  @note 仅生成逻辑占空比，硬件死区与载波相位同步由 BSP 实现。
 */
dpc_status_t dpc_spwm_1ph_run_f64(dpc_f64_t mod, dpc_f64_t guard, uint16_t mode, dpc_spwm_1ph_out_f64_t *out);

/** @brief 三相归一化 abc 调制指令转 SPWM 占空比（duty = 0.5 + 0.5*mod）。
 *  @param[in] mod 三相归一化调制量 [-]，各相有限且幅值 ≤ 2。
 *  @param[in] guard 最小占空比 [-]，有限且范围 [0, 0.5)。
 *  @param[out] duty 三相占空比 [-]，失败时置 {0.5, 0.5, 0.5}。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_spwm_3ph_abc_run_f64(const dpc_abc_f64_t *mod, dpc_f64_t guard, dpc_abc_f64_t *duty);

/** @brief 三相 Vdc 归一化 αβ 电压指令转 SPWM 占空比（线性区模长 ≤ 0.5）。
 *  @param[in] request Vdc 归一化 αβ 指令 [-]，有限且 |alpha|,|beta| ≤ 2。
 *  @param[in] guard 最小占空比 [-]，有限且范围 [0, 0.5)。
 *  @param[out] duty 三相占空比 [-]，失败时置 {0.5, 0.5, 0.5}。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 *  @note 与 dpc_svpwm_run_f64 采用一致的 Vdc 归一化刻度。
 */
dpc_status_t dpc_spwm_3ph_ab_run_f64(const dpc_ab_f64_t *request, dpc_f64_t guard, dpc_abc_f64_t *duty);

#ifdef __cplusplus
}
#endif
#endif
