/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_dsogi_pll_f32.h。 */
/** @file dpc_dsogi_pll_f64.h
 *  @brief 双 SOGI 正序提取及 SRF-PLL；锁定须持续确认。
 */
#ifndef DPC_DSOGI_PLL_F64_H
#define DPC_DSOGI_PLL_F64_H
#include "L2/ctrl/observer/dpc_sogi_f64.h"
#include "L2/ctrl/observer/dpc_srf_pll_f64.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct
{
    dpc_srf_pll_cfg_f64_t srf; /**< SRF 频率和 PI 上下界。 */
    dpc_f64_t k;               /**< 两路 SOGI 阻尼 (0,3]。 */
    dpc_f64_t min_amplitude;   /**< 正序最小幅值 [pu]，(0,1)。 */
    dpc_f64_t q_tolerance;     /**< 归一化 q 锁定阈值 [pu]，(0,1)。 */
    uint32_t confirm_ticks;    /**< 合格连续拍数 [4,10000]。 */
} dpc_dsogi_pll_cfg_f64_t;
typedef struct
{
    dpc_sogi_f64_t alpha;      /**< α 电压原始量的同相/正交。 */
    dpc_sogi_f64_t beta;       /**< β 电压原始量的同相/正交。 */
    dpc_srf_pll_f64_t pll;     /**< 正序 SRF 同步环。 */
    dpc_ab_f64_t positive;     /**< 正序矢量 [pu]。 */
    dpc_ab_f64_t negative;     /**< 负序矢量 [pu]。 */
    dpc_f64_t min2;            /**< 最小正序幅值平方 [pu²]。 */
    dpc_f64_t q_tolerance;     /**< 相位误差上限 [pu]。 */
    uint32_t confirm_ticks;    /**< 最小合格连续拍数。 */
    uint32_t stable;           /**< 已合格连续拍数。 */
    uint16_t valid;            /**< 有效锁定资格。 */
    uint16_t ready;            /**< 初始化成功。 */
} dpc_dsogi_pll_f64_t;
/** @brief 配置固定中心频率双 SOGI + SRF。
 *  @param[out] pll 失败清零。
 *  @param[in] cfg SOGI/PLL、幅值与连续合格窗口。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 *  @note 固定 SOGI 中心频率偏移会引入相位误差。
 */
dpc_status_t dpc_dsogi_pll_init_f64(dpc_dsogi_pll_f64_t *pll,
                                     const dpc_dsogi_pll_cfg_f64_t *cfg);
/** @brief 用同步 αβ 采样提取正负序并推进 PLL。
 *  @param[in,out] pll 有效独占实例。
 *  @param[in] ab 有限两正交量 [pu]，各分量绝对值≤2。
 *  @return DPC_OK / DPC_ERR_RANGE / DPC_ERR_STATE。
 *  @note 进入 valid 需幅值和 q 合格连续 confirm_ticks 拍；异常立即撤销资格。
 */
dpc_status_t dpc_dsogi_pll_run_f64(dpc_dsogi_pll_f64_t *pll, const dpc_ab_f64_t *ab);
/** @brief 清状态、双 SOGI 和 SRF 积分器，配置不变。
 *  @param[in,out] pll 有效独占实例。
 */
void dpc_dsogi_pll_reset_f64(dpc_dsogi_pll_f64_t *pll);
#ifdef __cplusplus
}
#endif
#endif
