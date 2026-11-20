/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_sogi_fll_f32.h
 *  @brief 带幅值资格和频率限幅的 Euler 双状态 SOGI-FLL。
 */
#ifndef DPC_SOGI_FLL_F32_H
#define DPC_SOGI_FLL_F32_H
#include "L0/core/dpc_types.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct
{
    dpc_f32_t ts;         /**< 采样 [s]，(0,1e-3]。 */
    dpc_f32_t omega_nom;  /**< 标称频率 [rad/s]。 */
    dpc_f32_t omega_min;  /**< 最低频率 [rad/s]。 */
    dpc_f32_t omega_max;  /**< 最高频率 [rad/s]。 */
    dpc_f32_t k;          /**< SOGI 阻尼 [-]，(0,3]。 */
    dpc_f32_t gamma;      /**< FLL 频率自适应率 [1/s²]，(0,1000]。 */
    dpc_f32_t min_signal; /**< 最小可信正交幅值 [pu]。 */
} dpc_sogi_fll_cfg_f32_t;
typedef struct
{
    dpc_f32_t ts;         /**< 采样 [s]。 */
    dpc_f32_t omega;      /**< 自适应角频率 [rad/s]。 */
    dpc_f32_t omega_nom;  /**< 复位标称频率 [rad/s]。 */
    dpc_f32_t omega_min;  /**< 频率下限 [rad/s]。 */
    dpc_f32_t omega_max;  /**< 频率上限 [rad/s]。 */
    dpc_f32_t k;          /**< SOGI 阻尼。 */
    dpc_f32_t gamma;      /**< FLL 自适应率。 */
    dpc_f32_t min2;       /**< 幅值门槛平方 [pu²]。 */
    dpc_f32_t alpha;      /**< SOGI 同相估计 [pu]。 */
    dpc_f32_t beta;       /**< 正交估计 [pu]。 */
    uint16_t ready;       /**< 初始化资格。 */
    uint16_t valid;       /**< 最近样本正交幅值合格。 */
} dpc_sogi_fll_f32_t;
/** @brief 配置连续 SOGI 一阶 Euler 近似与 FLL 频率限幅。
 *  @param[out] fll 失败清零。
 *  @param[in] cfg 保证 Ts*omega_max≤0.1；参数有限。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_sogi_fll_init_f32(dpc_sogi_fll_f32_t *fll,
                                    const dpc_sogi_fll_cfg_f32_t *cfg);
/** @brief 单拍频率适应和正交信号更新。
 *  @param[in,out] fll 有效实例。
 *  @param[in] sample 标幺输入 [-2,2]，非有限立即撤销资格。
 *  @return DPC_OK / DPC_ERR_RANGE / DPC_ERR_STATE。
 *  @note 运行 O(1) 无除法；gamma 的符号与正交方向按设计说明固定。
 */
dpc_status_t dpc_sogi_fll_run_f32(dpc_sogi_fll_f32_t *fll, dpc_f32_t sample);
/** @brief 清正交历史并将频率恢复标称。
 *  @param[in,out] fll 有效独占实例。
 */
void dpc_sogi_fll_reset_f32(dpc_sogi_fll_f32_t *fll);
#ifdef __cplusplus
}
#endif
#endif
