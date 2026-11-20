/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_srf_pll_f32.h。 */
/** @file dpc_srf_pll_f64.h
 *  @brief 归一化正交输入的 SRF-PLL，采用 PI 调频和有界角度积分。
 */
#ifndef DPC_SRF_PLL_F64_H
#define DPC_SRF_PLL_F64_H

#include "L2/ctrl/controller/dpc_pi_f64.h"
#include "L1/dsp/dpc_transform_f64.h"

#ifdef __cplusplus
extern "C" {
#endif

/** SRF-PLL 配置，所有角频率均为 rad/s。 */
typedef struct
{
    dpc_f64_t ts;           /**< 采样周期 [s]，范围 [1e-6, 1e-3]。 */
    dpc_f64_t kp;           /**< q 误差比例调频增益 [rad/s]，非负。 */
    dpc_f64_t ki;           /**< q 误差积分调频增益 [rad/s²]，非负。 */
    dpc_f64_t omega_nom;    /**< 标称角频率 [rad/s]，位于限制范围内。 */
    dpc_f64_t omega_min;    /**< 锁频下限 [rad/s]，严格正值。 */
    dpc_f64_t omega_max;    /**< 锁频上限 [rad/s]，不大于 1000。 */
} dpc_srf_pll_cfg_f64_t;

/** SRF-PLL 状态。 */
typedef struct
{
    dpc_pi_f64_t loop;      /**< q 误差 PI，直接产生频率偏移。 */
    dpc_f64_t    ts;        /**< 采样周期 [s]。 */
    dpc_f64_t    theta;     /**< 估计角度 [rad]，范围 [0,2π)。 */
    dpc_f64_t    omega;     /**< 估计角频率 [rad/s]。 */
    dpc_f64_t    omega_nom; /**< 标称角频率 [rad/s]。 */
    dpc_f64_t    q_error;   /**< 最近 Park-q 误差，无量纲，供上层失锁监控。 */
    dpc_f64_t    d_axis;    /**< 最近 Park-d 同相投影，用于避免反向锁定。 */
} dpc_srf_pll_f64_t;

#if !DPC_TARGET_CLA
/** @brief 配置 PI 频率限幅和角度积分。
 *  @param[out] pll 实例，失败时清零。
 *  @param[in] cfg 合法频率范围、采样率及 PI 参数。
 *  @return 状态码。
 *  @note CPU 初始化阶段，无动态内存。
 */
dpc_status_t dpc_srf_pll_init_f64(dpc_srf_pll_f64_t *pll, const dpc_srf_pll_cfg_f64_t *cfg);
#endif

/** @brief 归一化正交输入执行一次 Park-q 相位锁定。
 *  @param[in,out] pll 已初始化的独占实例。
 *  @param[in] ab 有限、近似单位幅值的正交 αβ 输入；幅值偏离会改变环路带宽。
 *  @return 本拍更新后的估计角 [rad]，范围 [0,2π)。
 *  @note 快速环，可在 CLA 上使用。无除法、动态分配或迭代求解。
 */
DPC_FORCE_INLINE dpc_f64_t dpc_srf_pll_run_f64(dpc_srf_pll_f64_t *pll, const dpc_ab_f64_t *ab)
{
    dpc_sincos_f64_t trig;
    dpc_dq_f64_t     dq;
    dpc_trig_sincos_f64(pll->theta, &trig);
    dpc_park_f64(ab, &trig, &dq);
    pll->d_axis  = dq.d;
    pll->q_error = dq.q;
    pll->omega   = pll->omega_nom + dpc_pi_run_f64(&pll->loop, dq.q);
    pll->theta += pll->omega * pll->ts;
    if (pll->theta >= DPC_M_TWO_PI_F64)
    {
        pll->theta -= DPC_M_TWO_PI_F64;
    }
    return pll->theta;
}


/** @brief SRF 原接口不变；新增锁定和失锁资格监测实例。 */
typedef struct
{
    dpc_srf_pll_f64_t pll;  /**< 原 SRF PI 与角度状态。 */
    dpc_f64_t min2;         /**< 最小有效正序幅值平方 [pu²]。 */
    dpc_f64_t q_tol;        /**< 最大 q 误差 [pu]。 */
    uint32_t confirm;       /**< 连续确认样本 [4,10000]。 */
    uint32_t count;         /**< 累积合格样本。 */
    uint16_t valid;         /**< 锁定资格。 */
} dpc_srf_pll_guard_f64_t;
/** @brief 配置独立 SRF PLL 信号资格和锁相环。
 *  @param[out] guard 失败清零。
 *  @param[in] cfg 原 PLL 参数。
 *  @param[in] min_amplitude [pu] 正序最小幅值 (0,1)。
 *  @param[in] q_tol [pu] 最大相位误差 (0,1)。
 *  @param[in] confirm 连续合格拍数 [4,10000]。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_srf_pll_guard_init_f64(dpc_srf_pll_guard_f64_t *guard,
                                         const dpc_srf_pll_cfg_f64_t *cfg,
                                         dpc_f64_t min_amplitude, dpc_f64_t q_tol,
                                         uint32_t confirm);
/** @brief 检查有限正交输入及连续锁定资格，异常安全复位。
 *  @param[in,out] guard 有效独占实例。
 *  @param[in] ab [pu] 两分量在 [-2,2]。
 *  @return DPC_OK / DPC_ERR_STATE / DPC_ERR_RANGE。
 *  @note 幅值不足时清 valid，不向原 PLL 传入零向量。
 */
dpc_status_t dpc_srf_pll_guard_run_f64(dpc_srf_pll_guard_f64_t *guard,
                                        const dpc_ab_f64_t *ab);
/** @brief 清同步 PI、角度及资格，不改配置。
 *  @param[in,out] guard 已初始化实例。
 */
void dpc_srf_pll_guard_reset_f64(dpc_srf_pll_guard_f64_t *guard);
#ifdef __cplusplus
}
#endif
#endif
