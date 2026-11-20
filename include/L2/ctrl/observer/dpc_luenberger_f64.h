/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_luenberger_f32.h。 */
/** @file dpc_luenberger_f64.h
 *  @brief 二状态线性离散 Luenberger 观测器，标量输入与输出。
 */
#ifndef DPC_LUENBERGER_F64_H
#define DPC_LUENBERGER_F64_H
#include "L0/core/dpc_types.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct
{
    dpc_f64_t a11;                /**< 离散系统矩阵首行。 */
    dpc_f64_t a12;                /**< 离散系统矩阵首行。 */
    dpc_f64_t a21;                /**< 离散系统矩阵次行。 */
    dpc_f64_t a22;                /**< 离散系统矩阵次行。 */
    dpc_f64_t b1;                 /**< 标量输入首状态系数。 */
    dpc_f64_t b2;                 /**< 标量输入次状态系数。 */
    dpc_f64_t c1;                 /**< 标量输出首状态系数。 */
    dpc_f64_t c2;                 /**< 标量输出次状态系数。 */
    dpc_f64_t l1;                 /**< 首观测校正系数。 */
    dpc_f64_t l2;                 /**< 次观测校正系数。 */
} dpc_luenberger_cfg_f64_t;
typedef struct
{
    dpc_luenberger_cfg_f64_t cfg; /**< 参数快照，运行只读。 */
    dpc_f64_t x1;                 /**< 首估计状态。 */
    dpc_f64_t x2;                 /**< 次估计状态。 */
    uint16_t ready;               /**< 初始化资格。 */
    uint16_t valid;               /**< 最后更新成功。 */
} dpc_luenberger_f64_t;
/** @brief 初始化二状态 LTI 观测器，参数范围 [-10,10]。
 *  @param[out] obs 失败清零。
 *  @param[in] cfg 离散状态空间矩阵 A/B/C、校正系数 L。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 *  @note 稳定性需由调用者证明：A-LC 的极点须在单位圆内。
 */
dpc_status_t dpc_luenberger_init_f64(dpc_luenberger_f64_t *obs,
                                      const dpc_luenberger_cfg_f64_t *cfg);
/** @brief x_next = A*x+B*u+L*(y-C*x)，有界单步。
 *  @param[in,out] obs 独占实例。
 *  @param[in] applied 已施加标量输入，|u|≤1e4。
 *  @param[in] measured 同拍测量输出，|y|≤1e4。
 *  @return DPC_OK / DPC_ERR_STATE / DPC_ERR_RANGE。
 */
dpc_status_t dpc_luenberger_run_f64(dpc_luenberger_f64_t *obs,
                                     dpc_f64_t applied, dpc_f64_t measured);
/** @brief 清估计状态，配置不变。
 *  @param[in,out] obs 已初始化实例。
 */
void dpc_luenberger_reset_f64(dpc_luenberger_f64_t *obs);
#ifdef __cplusplus
}
#endif
#endif
