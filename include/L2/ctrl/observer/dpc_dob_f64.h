/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_dob_f32.h。 */
/** @file dpc_dob_f64.h
 *  @brief 一阶离散线性对象输入端扰动观测器，限幅及复位。
 */
#ifndef DPC_DOB_F64_H
#define DPC_DOB_F64_H
#include "L0/core/dpc_types.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct
{
    dpc_f64_t a;               /**< 已辨识离散系统极点 [0,1)。 */
    dpc_f64_t b;               /**< 单拍输入增益，范围 (1e-6,10]。 */
    dpc_f64_t l1;              /**< 输出状态校正比例 (0,1]。 */
    dpc_f64_t l2;              /**< 输入扰动校正比例 (0,1]。 */
    dpc_f64_t disturbance_max; /**< 输入端扰动幅度上限 [输入单位]。 */
} dpc_dob_cfg_f64_t;
typedef struct
{
    dpc_f64_t a;               /**< 离散极点 [-]。 */
    dpc_f64_t b;               /**< 离散增益 [-]。 */
    dpc_f64_t l1;              /**< 残差反馈增益 [-]。 */
    dpc_f64_t l2_over_b;       /**< 输入扰动残差增益 [1/输入]。 */
    dpc_f64_t maximum;         /**< 最大扰动绝对值 [输入单位]。 */
    dpc_f64_t xhat;            /**< 对象内部状态预测值 [输出单位]。 */
    dpc_f64_t disturbance;     /**< 输入端扰动估计 [输入单位]。 */
    uint16_t ready;            /**< 初始化资格。 */
    uint16_t valid;            /**< 最后输入合法。 */
} dpc_dob_f64_t;
/** @brief 配置一阶状态与输入扰动观测的固定校正系数。
 *  @param[out] dob 失败清零。
 *  @param[in] cfg 有限极点、增益、校正系数和扰动限幅。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 *  @note 模型 y[n+1]=a*y[n]+b*(u[n]+d[n])，非通用高阶 DOB。
 */
dpc_status_t dpc_dob_init_f64(dpc_dob_f64_t *dob, const dpc_dob_cfg_f64_t *cfg);
/** @brief 根据同拍测得输出与上拍实际输入推进观测。
 *  @param[in,out] dob 有效独占实例。
 *  @param[in] measured 输出测量，有限且幅值≤1e4。
 *  @param[in] applied 已经施加的输入，有限且幅值≤1e4。
 *  @return DPC_OK / DPC_ERR_STATE / DPC_ERR_RANGE。
 *  @note 固定 O(1) 乘加，无运行除法；非法输入清当前有效性并清状态。
 */
dpc_status_t dpc_dob_run_f64(dpc_dob_f64_t *dob, dpc_f64_t measured, dpc_f64_t applied);
/** @brief 重置历史，不改变模型参数。
 *  @param[in,out] dob 已初始化实例。
 */
void dpc_dob_reset_f64(dpc_dob_f64_t *dob);
#ifdef __cplusplus
}
#endif
#endif
