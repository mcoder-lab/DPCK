/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_ato_f32.h。 */
/** @file dpc_ato_f64.h
 *  @brief 角度跟踪观测器：周期角差 PI + 角速度积分。
 */
#ifndef DPC_ATO_F64_H
#define DPC_ATO_F64_H

#include "L2/ctrl/controller/dpc_pi_f64.h"
#include "L1/math/dpc_angle_f64.h"

#ifdef __cplusplus
extern "C" {
#endif

/** ATO 的相角跟踪配置，速度限制允许正负。 */
typedef struct
{
    dpc_f64_t ts;          /**< 调用周期 [s]，范围 [1e-6,1e-3]。 */
    dpc_f64_t kp;          /**< 相位差到速度的比例增益 [1/s]，非负。 */
    dpc_f64_t ki;          /**< 相位差到速度的积分增益 [1/s²]，非负。 */
    dpc_f64_t speed_limit; /**< 最大估计电角速度 [rad/s]，正且 ≤ 1000。 */
} dpc_ato_cfg_f64_t;

/** 跟踪观测器状态。 */
typedef struct
{
    dpc_pi_f64_t loop;     /**< 限幅速度 PI。 */
    dpc_f64_t    ts;       /**< 采样周期 [s]。 */
    dpc_f64_t    theta;    /**< [0,2π) 的估计角度 [rad]。 */
    dpc_f64_t    omega;    /**< 有符号估计速度 [rad/s]。 */
} dpc_ato_f64_t;

#if !DPC_TARGET_CLA
/** @brief 配置 ATO。
 *  @param[out] ato 实例，失败清零。
 *  @param[in] cfg PI 增益、周期和限速。
 *  @return 状态码。
 */
dpc_status_t dpc_ato_init_f64(dpc_ato_f64_t *ato, const dpc_ato_cfg_f64_t *cfg);
#endif

/** @brief 根据有界外部角度修正观测器。
 *  @param[in,out] ato 独占已初始化实例。
 *  @param[in] measured 测得绝对角 [rad]，范围 [0,2π)，有限。
 *  @return 预测下一拍的角度 [rad]，范围 [0,2π)。
 *  @note 快速环与 CLA 兼容；相位跳变跨越 ±π 会按最短路径跟踪。
 */
DPC_FORCE_INLINE dpc_f64_t dpc_ato_run_f64(dpc_ato_f64_t *ato, dpc_f64_t measured)
{
    const dpc_f64_t error = dpc_angle_diff_f64(measured, ato->theta);
    ato->omega            = dpc_pi_run_f64(&ato->loop, error);
    ato->theta += ato->omega * ato->ts;
    if (ato->theta >= DPC_M_TWO_PI_F64)
    {
        ato->theta -= DPC_M_TWO_PI_F64;
    }
    else if (ato->theta < 0.0)
    {
        ato->theta += DPC_M_TWO_PI_F64;
    }
    return ato->theta;
}


/** @brief 预置电角 [0,2π) 并清追踪 PI，不修改原 ATO 参数。
 *  @param[in,out] ato 已初始化实例。
 *  @param[in] theta 有限绝对角度 [rad]。
 *  @return DPC_OK / DPC_ERR_STATE / DPC_ERR_RANGE。
 */
dpc_status_t dpc_ato_reset_f64(dpc_ato_f64_t *ato, dpc_f64_t theta);
/** @brief 拦截无效测量角，防止异常传播进入原有快速环。
 *  @param[in,out] ato 独占实例。
 *  @param[in] measured [rad]，有限且 [0,2π)。
 *  @param[out] theta 更新角度 [rad]，失败归零。
 *  @return DPC_OK / DPC_ERR_STATE / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_ato_run_checked_f64(dpc_ato_f64_t *ato,
                                      dpc_f64_t measured, dpc_f64_t *theta);

#ifdef __cplusplus
}
#endif
#endif
