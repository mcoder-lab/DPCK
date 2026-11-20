/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_smc_f32.h。 */
/** @file dpc_smc_f64.h
 *  @brief 边界层滑模控制器，有限带宽与受限积分。
 */
#ifndef DPC_SMC_F64_H
#define DPC_SMC_F64_H
#include "L0/core/dpc_types.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct
{
    dpc_f64_t ts;       /**< 采样周期 [1e-6,0.1] s。 */
    dpc_f64_t lambda;   /**< 积分误差滑模面系数 [0,100]。 */
    dpc_f64_t k_linear;/**< 连续反馈系数 [0,1000]。 */
    dpc_f64_t k_switch;/**< 饱和符号切换系数 [0,1000]。 */
    dpc_f64_t phi;      /**< 平滑边界层半厚 [0.001,1000]。 */
    dpc_f64_t out_min;  /**< 输出下限 [-1e6,1e6]。 */
    dpc_f64_t out_max;  /**< 输出上限，严格大于下限。 */
} dpc_smc_cfg_f64_t;
typedef struct
{
    dpc_f64_t ts;       /**< 有效采样周期。 */
    dpc_f64_t lambda;   /**< 滑模面积分增益。 */
    dpc_f64_t k_linear; /**< 连续控制增益。 */
    dpc_f64_t k_switch; /**< 边界层增益。 */
    dpc_f64_t inv_phi;  /**< 平滑层倒数。 */
    dpc_f64_t out_min;  /**< 输出下界。 */
    dpc_f64_t out_max;  /**< 输出上界。 */
    dpc_f64_t integ;    /**< 有界误差积分，[-1000,1000]。 */
    dpc_f64_t output;   /**< 最近输出。 */
    uint16_t  frozen;   /**< 禁止积分标志。 */
} dpc_smc_f64_t;

/** @brief 初始化控制器，失败清零。
 *  @param[out] smc 独占实例。
 *  @param[in] cfg 符合成员有限域的参数。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_smc_init_f64(dpc_smc_f64_t *smc, const dpc_smc_cfg_f64_t *cfg);

/** @brief 一拍滑模边界层输出。
 *  @param[in,out] smc 有效实例。
 *  @param[in] error 有限误差，幅值≤1000。
 *  @return 限幅输出。
 *  @note 每拍恒定次数，无除法。
 */
dpc_f64_t dpc_smc_run_f64(dpc_smc_f64_t *smc, dpc_f64_t error);

/** @brief 复位积分并切换冻结状态。
 *  @param[in,out] smc 已初始化实例。
 *  @param[in] frozen 非零时冻结积分。
 */
void dpc_smc_reset_f64(dpc_smc_f64_t *smc, uint16_t frozen);
#ifdef __cplusplus
}
#endif
#endif
