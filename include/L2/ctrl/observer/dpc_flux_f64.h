/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_flux_f32.h。 */
/** @file dpc_flux_f64.h
 *  @brief PMSM 基于旋转坐标系电压方程的永磁磁链观测（中高速有效）。
 */
#ifndef DPC_FLUX_F64_H
#define DPC_FLUX_F64_H
#include "L0/core/dpc_types.h"
#ifdef __cplusplus
extern "C" {
#endif

/** 电机参数和有界低通；低速无反电势时不能观测永磁磁链。 */
typedef struct
{
    dpc_f64_t ts;        /**< 每拍周期 [s]。 */
    dpc_f64_t rs;        /**< 相电阻 [Ω]，包含测量已补偿的逆变器压降。 */
    dpc_f64_t ld;        /**< d 轴电感 [H]。 */
    dpc_f64_t lq;        /**< q 轴电感 [H]。 */
    dpc_f64_t tau;       /**< 磁链估计低通时间常数 [s]。 */
    dpc_f64_t omega_min; /**< 最小可观测电角速度绝对值 [rad/s]。 */
    dpc_f64_t flux_max;  /**< 磁链可信上界 [Wb]。 */
} dpc_flux_cfg_f64_t;

/** 无电压积分漂移的 q 电压方程磁链估计器。 */
typedef struct
{
    dpc_f64_t rs;        /**< 电阻 [Ω]。 */
    dpc_f64_t ld;        /**< d 轴电感 [H]。 */
    dpc_f64_t lq;        /**< q 轴电感 [H]。 */
    dpc_f64_t inv_ts;    /**< 预计算 1/Ts [Hz]。 */
    dpc_f64_t alpha;     /**< 滤波离散系数。 */
    dpc_f64_t omega_min; /**< 最小可观测速度。 */
    dpc_f64_t flux_max;  /**< 估计值幅值上限。 */
    dpc_f64_t prev_iq;   /**< 上次 q 轴电流 [A]。 */
    dpc_f64_t flux;      /**< 估计磁链 [Wb]。 */
    uint32_t  primed;    /**< 已有上一拍 q 轴电流。 */
    uint32_t  valid;     /**< 当前速度足够且数值合理。 */
    uint32_t  ready;     /**< 初始化完成。 */
} dpc_flux_f64_t;

/** @brief 初始化磁链观测，非有限和失稳参数直接拒绝。 */
dpc_status_t dpc_flux_init_f64(dpc_flux_f64_t *obs, const dpc_flux_cfg_f64_t *cfg);

/** @brief 使用已校正的 d/q 端电压、电流与电角速度更新磁链。
 *  @param[in] vq q 轴端电压 [V]。
 *  @param[in] id d 轴电流 [A]。
 *  @param[in] iq q 轴电流 [A]。
 *  @param[in] omega 电角速度 [rad/s]，已由传感器或可靠观测器提供。
 *  @return DPC_OK 时 valid 为 1；低速/首拍为 DPC_ERR_STATE；异常为 DPC_ERR_NUMERIC。
 *  @note 无法在零速辨识 ψf；输入需要真实电压补偿和同步时间戳。
 */
dpc_status_t dpc_flux_run_f64(dpc_flux_f64_t *obs, dpc_f64_t vq, dpc_f64_t id, dpc_f64_t iq, dpc_f64_t omega);

/** @brief 清磁链历史及低速失效资格，不修改电机参数。
 *  @param[in,out] obs 有效独占实例。
 */
void dpc_flux_reset_f64(dpc_flux_f64_t *obs);

#ifdef __cplusplus
}
#endif
#endif
