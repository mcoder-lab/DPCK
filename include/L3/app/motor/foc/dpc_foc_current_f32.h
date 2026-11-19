/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_foc_current_f32.h
 *  @brief 编码器 FOC 的共享 CPU／CLA 电流环内核。
 */
#ifndef DPC_FOC_CURRENT_F32_H
#define DPC_FOC_CURRENT_F32_H

#include "L2/ctrl/controller/dpc_pi_f32.h"
#include "L2/pe/modulation/dpc_svpwm_f32.h"
#include "L2/pe/modulation/dpc_deadtime_comp_f32.h"

#ifdef __cplusplus
extern "C"
{
#endif

    /** d/q 电流环配置。两轴的 PI 采样周期必须等于电流环周期。 */
    typedef struct
    {
        dpc_pi_cfg_f32_t d;             /**< d 轴电流 PI ([A] 输入，[V] 输出)。 */
        dpc_pi_cfg_f32_t q;             /**< q 轴电流 PI ([A] 输入，[V] 输出)。 */
        dpc_f32_t        ld;            /**< d 轴电感 [H]，范围 [0, 1]。 */
        dpc_f32_t        lq;            /**< q 轴电感 [H]，范围 [0, 1]。 */
        dpc_f32_t        flux;          /**< 永磁磁链 [Wb]，范围 [0, 1]。 */
        dpc_f32_t        duty_guard;    /**< 最小脉宽占空比 [-]，范围 [0, 0.2]。 */
        dpc_f32_t        dead_fraction; /**< 死区与 PWM 周期之比 [-]，范围 [0, 0.1]。 */
        dpc_f32_t        dead_band;     /**< 死区补偿过零电流半宽 [A]。 */
    } dpc_foc_current_cfg_f32_t;

    /** 电流环工作状态。CPU 与 CLA 通信使用定宽字段，无指针。 */
    typedef struct
    {
        dpc_pi_f32_t d;         /**< d 轴 PI。 */
        dpc_pi_f32_t q;         /**< q 轴 PI。 */
        dpc_f32_t    ld;        /**< d 轴电感 [H]。 */
        dpc_f32_t    lq;        /**< q 轴电感 [H]。 */
        dpc_f32_t    flux;      /**< 永磁磁链 [Wb]。 */
        dpc_f32_t    guard;     /**< 最小占空比 [-]。 */
        dpc_f32_t radius_ratio; /**< 留足死区补偿余量后的电压圆与母线电压比 [-]。 */
        dpc_deadtime_comp_f32_t deadtime; /**< 死区补偿系数。 */
    } dpc_foc_current_f32_t;

    /** 快速环输入。所有浮点成员由应用保证有限。 */
    typedef struct
    {
        dpc_abc_f32_t i;       /**< 相电流 [A]，每相幅值 ≤ 1e6。 */
        dpc_dq_f32_t  ref;     /**< d/q 轴目标 [A]，幅值 ≤ 1e6。 */
        dpc_f32_t     theta_e; /**< [0, 2π) 的电角度 [rad]。 */
        dpc_f32_t     omega_e; /**< 电角速度 [rad/s]，幅值 ≤ 1.28e7。 */
        dpc_f32_t     vdc;     /**< 母线电压 [V]，范围 [1e-3, 1e6]。 */
        dpc_f32_t     inv_vdc; /**< 同一母线采样的倒数 [1/V]。 */
    } dpc_foc_current_in_f32_t;

    /** 快速环输出。 */
    typedef struct
    {
        dpc_abc_f32_t duty;      /**< 三相占空比 [-]，范围 [guard, 1-guard]。 */
        dpc_dq_f32_t  current;   /**< 测量电流 [A]，旋转坐标系。 */
        dpc_dq_f32_t  voltage;   /**< 电压圆限幅后的 d/q 电压 [V]。 */
        uint32_t      saturated; /**< 电压矢量限幅时为 1。 */
    } dpc_foc_current_out_f32_t;

#if !DPC_TARGET_CLA
    /** @brief 配置 d/q 电流环。
 *  @param[out] loop 实例，失败清零。
 *  @param[in] cfg 有效参数、非负增益及合法电压限幅。
 *  @return 状态码。
 *  @note 初始化阶段。
 */
    dpc_status_t dpc_foc_current_init_f32(dpc_foc_current_f32_t *          loop,
                                          const dpc_foc_current_cfg_f32_t *cfg);
#endif

    /** @brief 运行 Clarke/Park、电流 PI、解耦、限幅和 SVPWM。
 *  @param[in,out] loop 同一执行上下文独占的电流环。
 *  @param[in] in 已校验的物理量及同拍母线倒数。
 *  @param[out] out d/q 状态和占空比。
 *  @note 快速环、CLA 可用，不访问寄存器。不同实例可并行。
 */
    DPC_FORCE_INLINE void dpc_foc_current_run_f32(dpc_foc_current_f32_t *         loop,
                                                  const dpc_foc_current_in_f32_t *in,
                                                  dpc_foc_current_out_f32_t *     out)
    {
        dpc_sincos_f32_t trig;
        dpc_ab_f32_t     stationary;
        dpc_trig_sincos_f32(in->theta_e, &trig);
        dpc_clarke_f32(&in->i, &stationary);
        dpc_park_f32(&stationary, &trig, &out->current);

        const dpc_f32_t err_d      = in->ref.d - out->current.d;
        const dpc_f32_t err_q      = in->ref.q - out->current.q;
        const dpc_f32_t integral_d = loop->d.integ;
        const dpc_f32_t integral_q = loop->q.integ;
        dpc_f32_t vd = dpc_pi_run_f32(&loop->d, err_d) - in->omega_e * loop->lq * out->current.q;
        dpc_f32_t vq = dpc_pi_run_f32(&loop->q, err_q) +
                       in->omega_e * (loop->ld * out->current.d + loop->flux);
        const dpc_f32_t radius = in->vdc * loop->radius_ratio;
        const dpc_f32_t square = vd * vd + vq * vq;

        out->saturated = 0u;
        if (square > radius * radius)
        {
            /* 共同比例缩放保留 d/q 方向；冻结仍在向电压圆外积分的轴。 */
            const dpc_f32_t scale = radius * dpc_port_rsqrt_f32(square);
            if (err_d * vd > 0.0f)
            {
                loop->d.integ = integral_d;
            }
            if (err_q * vq > 0.0f)
            {
                loop->q.integ = integral_q;
            }
            vd *= scale;
            vq *= scale;
            out->saturated = 1u;
        }

        out->voltage.d                = vd;
        out->voltage.q                = vq;
        const dpc_dq_f32_t normalized = {vd * in->inv_vdc, vq * in->inv_vdc};
        dpc_park_inv_f32(&normalized, &trig, &stationary);
        dpc_svpwm_run_f32(&stationary, loop->guard, &out->duty);
        out->duty.a = dpc_deadtime_comp_run_f32(&loop->deadtime, out->duty.a, in->i.a, loop->guard);
        out->duty.b = dpc_deadtime_comp_run_f32(&loop->deadtime, out->duty.b, in->i.b, loop->guard);
        out->duty.c = dpc_deadtime_comp_run_f32(&loop->deadtime, out->duty.c, in->i.c, loop->guard);
    }

#ifdef __cplusplus
}
#endif
#endif
