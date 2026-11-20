/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_thi_f32.h。 */
/** @file dpc_thi_f64.h
 *  @brief 三相三次谐波注入调制（代数 αβ 入口与显式电角度入口）。
 */
#ifndef DPC_THI_F64_H
#define DPC_THI_F64_H

#include "L1/math/dpc_basic_f64.h"
#include "L1/math/dpc_trig_f64.h"
#include "L1/dsp/dpc_transform_f64.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 最优三次谐波注入系数 1/6（可将线性调制半径由 0.5 提升至 1/√3）。 */
#define DPC_THI_K3_OPT_F64 0.16666666666666666

/** @brief 基于代数恒等式的无三角三次谐波注入调制。
 *  @param[in] request Vdc 归一化 αβ 指令 [-]，有限且 |alpha|,|beta| ≤ 2。
 *  @param[in] k3 三次谐波注入系数 [-]，有限且范围 [0, 0.25]；最优值 1/6。
 *  @param[in] guard 最小占空比 [-]，有限且范围 [0, 0.5)。
 *  @param[out] duty 三相占空比 [-]，失败时置中性值 {0.5, 0.5, 0.5}。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 *  @note 利用 4·va·vb·vc/(α²+β²) = M·cos(3θ)，无需运行期三角函数。
 */
dpc_status_t dpc_thi_ab_run_f64(const dpc_ab_f64_t *request, dpc_f64_t k3, dpc_f64_t guard, dpc_abc_f64_t *duty);

/** @brief 基于幅值与电角度的三次谐波注入调制。
 *  @param[in] magnitude Vdc 归一化相电压幅值 [-]，有限且范围 [0, 1]。
 *  @param[in] theta 电角度 [rad]，有限且范围 [-2π, 2π]。
 *  @param[in] k3 三次谐波注入系数 [-]，有限且范围 [0, 0.25]；最优值 1/6。
 *  @param[in] guard 最小占空比 [-]，有限且范围 [0, 0.5)。
 *  @param[out] duty 三相占空比 [-]，失败时置中性值 {0.5, 0.5, 0.5}。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 *  @note 仅调用一次 sincos 并由 4·cos³θ - 3·cosθ 计算 cos(3θ)。
 */
dpc_status_t dpc_thi_angle_run_f64(dpc_f64_t magnitude, dpc_f64_t theta, dpc_f64_t k3, dpc_f64_t guard,
                                   dpc_abc_f64_t *duty);

#ifdef __cplusplus
}
#endif
#endif
