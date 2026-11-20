/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_ddsrf_pll_f32.h。 */
/** @file dpc_ddsrf_pll_f64.h
 *  @brief 基于 2θ 交叉耦合补偿的双同步参考坐标系 PLL。
 */
#ifndef DPC_DDSRF_PLL_F64_H
#define DPC_DDSRF_PLL_F64_H
#include "L2/ctrl/observer/dpc_srf_pll_f64.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct
{
    dpc_srf_pll_cfg_f64_t srf; /**< 原 SRF 频率配置。 */
    dpc_f64_t tau;             /**< dq 正负序解耦低通 [s]，≥Ts。 */
    dpc_f64_t min_amplitude;   /**< 正序 d 轴有效门限 [pu]。 */
    dpc_f64_t q_tolerance;     /**< 锁定 q 轴误差上限 [pu]。 */
    uint32_t confirm_ticks;    /**< 连续锁定资格 [4,10000]。 */
} dpc_ddsrf_pll_cfg_f64_t;
typedef struct
{
    dpc_srf_pll_f64_t pll;     /**< 正序 PI 频率锁相。 */
    dpc_dq_f64_t pos;          /**< 正序 dq 低通输出 [pu]。 */
    dpc_dq_f64_t neg;          /**< 负序 dq 低通输出 [pu]。 */
    dpc_f64_t alpha;           /**< LPF BE 更新系数 [0,1]。 */
    dpc_f64_t min_d;           /**< 正序最小同相幅值 [pu]。 */
    dpc_f64_t q_tolerance;     /**< 相位资格阈值 [pu]。 */
    uint32_t confirm_ticks;    /**< 需要连续拍数。 */
    uint32_t stable;           /**< 已连续合格。 */
    uint16_t valid;            /**< 同步资格。 */
    uint16_t ready;            /**< 已配置。 */
} dpc_ddsrf_pll_f64_t;
/** @brief 配置双同步旋转解耦并预计算低通系数。
 *  @param[out] pll 失败清零。
 *  @param[in] cfg 时间常数、正序有效性及 SRF 参数。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 *  @note 适用于双相正交 αβ 输入，不替代单相 SOGI。
 */
dpc_status_t dpc_ddsrf_pll_init_f64(dpc_ddsrf_pll_f64_t *pll,
                                     const dpc_ddsrf_pll_cfg_f64_t *cfg);
/** @brief 计算正负序分离和 PLL 角速度更新。
 *  @param[in,out] pll 独占状态。
 *  @param[in] ab 有限正交输入，各分量绝对值≤2 [pu]。
 *  @return DPC_OK / DPC_ERR_RANGE / DPC_ERR_STATE。
 *  @note 每拍固定次数三角运算，CPU/目标 WCET 须实测。
 */
dpc_status_t dpc_ddsrf_pll_run_f64(dpc_ddsrf_pll_f64_t *pll, const dpc_ab_f64_t *ab);
/** @brief 显式清同步资格、dq 历史和 PI 积分。
 *  @param[in,out] pll 有效实例。
 */
void dpc_ddsrf_pll_reset_f64(dpc_ddsrf_pll_f64_t *pll);
#ifdef __cplusplus
}
#endif
#endif
