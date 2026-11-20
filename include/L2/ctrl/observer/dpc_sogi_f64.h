/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_sogi_f32.h。 */
/** @file dpc_sogi_f64.h
 *  @brief 独立固定频率 SOGI 正交信号发生器，双线性离散。
 */
#ifndef DPC_SOGI_F64_H
#define DPC_SOGI_F64_H
#include "L1/dsp/dpc_transform_f64.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct
{
    dpc_f64_t ts;          /**< 采样 [s]，范围 [1e-6,1e-3]。 */
    dpc_f64_t omega;       /**< SOGI 中心频率 [rad/s]，(0,1000]。 */
    dpc_f64_t k;           /**< 正交阻尼 [-]，(0,3]。 */
    dpc_f64_t input_scale; /**< 单位转换倍率 [-]，(0,1e6]。 */
} dpc_sogi_cfg_f64_t;
typedef struct
{
    dpc_f64_t aa;          /**< α→α 转移 [-]。 */
    dpc_f64_t ab;          /**< β→α 转移 [-]。 */
    dpc_f64_t ba;          /**< α→β 转移 [-]。 */
    dpc_f64_t bb;          /**< β→β 转移 [-]。 */
    dpc_f64_t au;          /**< 采样输入 α 系数 [-]。 */
    dpc_f64_t bu;          /**< 采样输入 β 系数 [-]。 */
    dpc_f64_t scale;       /**< 采样量纲倍率 [-]。 */
    dpc_f64_t previous;    /**< 前拍输入 [pu]。 */
    dpc_ab_f64_t out;      /**< 同相 α 和正交 β [pu]。 */
    uint16_t ready;        /**< 初始化资格。 */
} dpc_sogi_f64_t;
/** @brief 离散化单路 SOGI；失败清零。
 *  @param[out] sogi 独占实例。
 *  @param[in] cfg 中心频率、阻尼、缩放，Ts*omega≤0.5。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 *  @note CPU 初始化含除法，单路输出不可自动推断 PLL 已锁定。
 */
dpc_status_t dpc_sogi_init_f64(dpc_sogi_f64_t *sogi, const dpc_sogi_cfg_f64_t *cfg);
/** @brief 推进一个有限样本，异常时清动态状态并失效。
 *  @param[in,out] sogi 独占实例。
 *  @param[in] sample 输入，归一化后 |sample*scale|≤2。
 *  @param[out] out 正交输出，错误时归零。
 *  @return DPC_OK / DPC_ERR_STATE / DPC_ERR_RANGE。
 *  @note 固定 O(1) 乘加，无运行期除法。
 */
dpc_status_t dpc_sogi_run_f64(dpc_sogi_f64_t *sogi, dpc_f64_t sample, dpc_ab_f64_t *out);
/** @brief 显式清滤波历史但保留离散参数。
 *  @param[in,out] sogi 已初始化独占实例。
 */
void dpc_sogi_reset_f64(dpc_sogi_f64_t *sogi);
#ifdef __cplusplus
}
#endif
#endif
