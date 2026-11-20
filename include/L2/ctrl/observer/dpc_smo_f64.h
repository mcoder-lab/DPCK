/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_smo_f32.h。 */
/** @file dpc_smo_f64.h
 *  @brief PMSM αβ 滑模电流观测器：饱和注入、低通反电势和 SRF-PLL。
 */
#ifndef DPC_SMO_F64_H
#define DPC_SMO_F64_H

#include "L2/ctrl/observer/dpc_srf_pll_f64.h"

#ifdef __cplusplus
extern "C" {
#endif

/** SMO 系数；均为连续域物理量，CPU 初始化时离散化。 */
typedef struct
{
    dpc_srf_pll_cfg_f64_t pll;           /**< 反电势角度同步环，单向正转。 */
    dpc_f64_t             rs;            /**< 定子电阻 [Ω]，正且 ≤ 100。 */
    dpc_f64_t             ls;            /**< 电流模型等效电感 [H]，范围 [1e-5,0.1]。 */
    dpc_f64_t             slide_gain;    /**< 饱和滑模注入增益 [V]，正且 ≤ 100。 */
    dpc_f64_t             boundary;      /**< 线性边界层电流半宽 [A]，正且 ≤ 100。 */
    dpc_f64_t             emf_tau;       /**< 反电势指数滤波时间 [s]。 */
    dpc_f64_t             emf_scale;     /**< 反电势电压转标幺倍率 [1/V]。 */
    dpc_f64_t             emf_min;       /**< 反电势锁定准入阈值 [V]，正。 */
    dpc_f64_t             q_tolerance;   /**< 相位 q 误差阈值 [-]，范围 (0,1)。 */
    uint32_t              confirm_ticks; /**< 有效锁定至少连续采样数 [10,10000]。 */
} dpc_smo_cfg_f64_t;

/** SMO 运行状态，原始反馈和物理电压单位由调用者负责。 */
typedef struct
{
    dpc_srf_pll_f64_t pll;               /**< 基于滤波反电势的 SRF-PLL。 */
    dpc_ab_f64_t      i_model;           /**< αβ 模型电流 [A]。 */
    dpc_ab_f64_t      emf;               /**< 估计 αβ 反电势 [V]。 */
    dpc_f64_t         ts_over_l;         /**< 离散电流积分系数 [1/H]。 */
    dpc_f64_t         rs;                /**< 定子电阻 [Ω]。 */
    dpc_f64_t         slide_gain;        /**< 饱和注入电压幅值 [V]。 */
    dpc_f64_t         inv_boundary;      /**< 边界层电流倍率 [1/A]。 */
    dpc_f64_t         emf_alpha;         /**< 反电势滤波单拍系数 [-]。 */
    dpc_f64_t         emf_scale;         /**< 电压标幺倍率 [1/V]。 */
    dpc_f64_t         emf_min2;          /**< 反电势电压阈值平方 [V²]。 */
    dpc_f64_t         emf_tau;           /**< 滤波相位超前补偿 [s]。 */
    dpc_f64_t         q_tolerance;       /**< Park-q 相位误差门限。 */
    dpc_f64_t         theta;             /**< 补偿滤波延迟后的估计角度 [rad]。 */
    uint32_t          confirm_ticks;     /**< 锁定资格所需采样数。 */
    uint32_t          stable;            /**< 连续合格样本数，限幅计数。 */
    uint32_t          unlock;            /**< 连续不合格样本数。 */
    uint32_t          valid;             /**< 反电势幅值与相位已连续合格时为 1。 */
} dpc_smo_f64_t;

#if !DPC_TARGET_CLA
/** @brief 验证 Euler 电流模型数值稳定限，配置 PLL 与低通参数。
 *  @param[out] smo 失败时置零的实例。
 *  @param[in] cfg 有界电机参数及锁定资格。
 *  @return 状态码。
 */
dpc_status_t dpc_smo_init_f64(dpc_smo_f64_t *smo, const dpc_smo_cfg_f64_t *cfg);
#endif

/** @brief 滑模反电势观测与连续锁定资格；必须在 PWM 电压采样之后执行。
 *  @param[in,out] smo 独占已初始化实例。
 *  @param[in] v 已施加在电机上的 αβ 平均电压 [V]，同拍且有限。
 *  @param[in] i 同拍 αβ 电流 [A]，有限。
 *  @note 运行路径无求根、除法、动态分配；电压和电流量程由上层保护。
 *        在零速反电势不足时 valid 始终为零，不得直接用作启动角。
 */
DPC_FORCE_INLINE void dpc_smo_run_f64(dpc_smo_f64_t *smo, const dpc_ab_f64_t *v, const dpc_ab_f64_t *i)
{
    const dpc_f64_t e_a    = smo->i_model.alpha - i->alpha;
    const dpc_f64_t e_b    = smo->i_model.beta - i->beta;
    dpc_f64_t       sign_a = e_a * smo->inv_boundary;
    dpc_f64_t       sign_b = e_b * smo->inv_boundary;
    if (sign_a > 1.0)
    {
        sign_a = 1.0;
    }
    else if (sign_a < -1.0)
    {
        sign_a = -1.0;
    }
    if (sign_b > 1.0)
    {
        sign_b = 1.0;
    }
    else if (sign_b < -1.0)
    {
        sign_b = -1.0;
    }
    const dpc_f64_t z_a = smo->slide_gain * sign_a;
    const dpc_f64_t z_b = smo->slide_gain * sign_b;
    smo->i_model.alpha += smo->ts_over_l * (v->alpha - smo->rs * smo->i_model.alpha - z_a);
    smo->i_model.beta += smo->ts_over_l * (v->beta - smo->rs * smo->i_model.beta - z_b);
    smo->emf.alpha += smo->emf_alpha * (z_a - smo->emf.alpha);
    smo->emf.beta += smo->emf_alpha * (z_b - smo->emf.beta);
    const dpc_ab_f64_t bemf = {smo->emf.beta * smo->emf_scale, -smo->emf.alpha * smo->emf_scale};
    smo->theta              = dpc_srf_pll_run_f64(&smo->pll, &bemf) + smo->pll.omega * smo->emf_tau;
    if (smo->theta >= DPC_M_TWO_PI_F64)
    {
        smo->theta -= DPC_M_TWO_PI_F64;
    }
    const dpc_f64_t amplitude2 = smo->emf.alpha * smo->emf.alpha + smo->emf.beta * smo->emf.beta;
    const dpc_f64_t q          = smo->pll.q_error;
    /* 进入锁定要求严格的 q 误差，退出使用 1.5 倍门限滞回，避免
     * 电网/负载瞬态或不同数学后端产生的门限抖动误触发估计失锁。
     * 持续超过退出阈值仍必须确认故障，不永久保持上一拍锁定。
     */
    const dpc_f64_t exit_scale = (smo->valid != 0u) ? 1.5 : 1.0;
    const dpc_f64_t q_limit    = smo->q_tolerance * exit_scale;
    if (amplitude2 >= smo->emf_min2 && smo->pll.d_axis > 0.15 && q < q_limit && q > -q_limit)
    {
        if (smo->stable < smo->confirm_ticks)
        {
            ++smo->stable;
        }
        smo->unlock = 0u;
        if (smo->stable >= smo->confirm_ticks)
        {
            smo->valid = 1u;
        }
    }
    else
    {
        smo->stable = 0u;
        if (smo->unlock < smo->confirm_ticks)
        {
            ++smo->unlock;
        }
        if (smo->unlock >= smo->confirm_ticks)
        {
            smo->valid = 0u;
        }
    }
}


/** @brief 清滑模模型、PLL 积分、失锁资格，保留配置。
 *  @param[in,out] smo 已初始化实例。
 */
void dpc_smo_reset_f64(dpc_smo_f64_t *smo);
/** @brief 有限范围核验后调用旧滑模快环，异常立即撤销资格。
 *  @param[in,out] smo 有效独占实例。
 *  @param[in] v 同拍实际电压 αβ，各分量 [-1000,1000] [V]。
 *  @param[in] i 同拍电流 αβ，各分量 [-100,100] [A]。
 *  @return DPC_OK / DPC_ERR_RANGE / DPC_ERR_STATE。
 */
dpc_status_t dpc_smo_run_checked_f64(dpc_smo_f64_t *smo,
                                      const dpc_ab_f64_t *v, const dpc_ab_f64_t *i);

#ifdef __cplusplus
}
#endif
#endif
