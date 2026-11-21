/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_mc_hfi_f32.h
 *  @brief 高频脉振方波注入（HFI）零/低速无感 IPMSM FOC、磁极极性辨识与中高速 SMO 无缝融合切换。
 */
#ifndef DPC_MC_HFI_F32_H
#define DPC_MC_HFI_F32_H

#include "L1/dsp/dpc_transform_f32.h"
#include "L1/math/dpc_angle_f32.h"
#include "L2/ctrl/controller/dpc_pi_f32.h"
#include "L2/ctrl/observer/dpc_ato_f32.h"
#include "L2/ctrl/observer/dpc_smo_f32.h"
#include "L2/pe/modulation/dpc_deadtime_comp_f32.h"
#include "L2/pe/modulation/dpc_svpwm_f32.h"
#include "L2/pe/protect/dpc_fault.h"

#ifdef __cplusplus
extern "C" {
#endif

/** HFI 全速域无感状态机阶段。 */
#define DPC_HFI_STATE_STOP 0u
#define DPC_HFI_STATE_LOCK 1u
#define DPC_HFI_STATE_POLARITY 2u
#define DPC_HFI_STATE_RUN 3u

/** HFI 控制模式：0 速度闭环，1 直接 q 轴电流（转矩）模式。 */
#define DPC_HFI_MODE_SPEED 0u
#define DPC_HFI_MODE_TORQUE 1u

/** 高频注入零低速 + SMO 中高速融合无感 FOC 配置参数。 */
typedef struct
{
    dpc_pi_cfg_f32_t  id_pi;                /**< d 轴基波电流 PI（[A]→[V]），ts 须等于快环周期。 */
    dpc_pi_cfg_f32_t  iq_pi;                /**< q 轴基波电流 PI（[A]→[V]），ts 须等于快环周期。 */
    dpc_pi_cfg_f32_t  speed_pi;             /**< 机械角速度外环 PI（[rad/s]→[A]），ts 须等于快环周期。 */
    dpc_ato_cfg_f32_t ato;                  /**< HFI 角度跟踪观测器（ATO），ts 须等于快环周期。 */
    dpc_smo_cfg_f32_t smo;                  /**< 中高速滑模反电势观测器（SMO），pll.ts 须等于快环周期。 */
    dpc_f32_t         ts;                   /**< 快环周期 [s]，范围 [1e-6, 1e-3]。 */
    dpc_f32_t         ld;                   /**< d 轴电感 [H]，> 0。 */
    dpc_f32_t         lq;                   /**< q 轴电感 [H]，严格 > ld（需具备凸极性）。 */
    dpc_f32_t         flux;                 /**< 永磁磁链 ψf [Wb]，> 0。 */
    uint32_t          pole_pairs;           /**< 电机极对数 [1, 128]。 */
    dpc_f32_t         v_hfi;                /**< 估计 d 轴脉振方波注入电压幅值 [V]，> 0。 */
    dpc_f32_t         v_pol;                /**< 磁极极性辨识 d 轴脉冲电压幅值 [V]，≥ 0。 */
    dpc_f32_t         pol_margin;           /**< N/S 极饱和电流幅值翻转判据余量 [A]，≥ 0。 */
    uint32_t          lock_ticks;           /**< 启动初始 HFI 锁角持续拍数 [20, 20000]。 */
    uint32_t          polarity_ticks;       /**< 磁极极性辨识总拍数（0 跳过，或 [16, 4000]）。 */
    dpc_f32_t         omega_blend_lo;       /**< HFI→SMO 融合下限电角速度 [rad/s]，> 0。 */
    dpc_f32_t         omega_blend_hi;       /**< HFI→SMO 融合上限电角速度 [rad/s]，> omega_blend_lo。 */
    dpc_f32_t         i_limit;              /**< q 轴转矩电流限幅 [A]，> 0。 */
    dpc_f32_t         i_trip;               /**< 相电流过流保护门限 [A]，> i_limit。 */
    dpc_f32_t         bus_min;              /**< 直流母线欠压门限 [V]，> 0。 */
    dpc_f32_t         bus_max;              /**< 直流母线过压门限 [V]，> bus_min。 */
    dpc_f32_t         speed_limit;          /**< 机械角速度指令限幅 [rad/s]，> 0。 */
    dpc_f32_t         duty_guard;           /**< SVPWM 最小占空比留边 [-]，范围 [0, 0.15]。 */
    dpc_f32_t         dead_fraction;        /**< 死区比例 [-]，范围 [0, 0.1]。 */
    dpc_f32_t         dead_band;            /**< 死区补偿过零半宽 [A]，≥ 0。 */
} dpc_mc_hfi_cfg_f32_t;

/** HFI 全速域无感 FOC 快环单拍输入。 */
typedef struct
{
    dpc_abc_f32_t currents;                 /**< 同拍三相相电流 [A]。 */
    dpc_f32_t     vdc;                      /**< 同拍直流母线电压 [V]。 */
    dpc_f32_t     omega_m_ref;              /**< 速度模式目标机械角速度 [rad/s]。 */
    dpc_f32_t     iq_cmd;                   /**< 转矩模式目标 q 轴电流 [A]。 */
    uint32_t      mode;                     /**< DPC_HFI_MODE_SPEED 或 DPC_HFI_MODE_TORQUE。 */
    uint32_t      sample_valid;             /**< ADC 采样有效为 1。 */
    uint32_t      interlock_ok;             /**< 硬件互锁与门极正常为 1。 */
    uint32_t      enable;                   /**< 软件使能 0 或 1。 */
} dpc_mc_hfi_in_f32_t;

/** HFI 全速域无感 FOC 快环输出。 */
typedef struct
{
    dpc_abc_f32_t duty;                     /**< 三相 SVPWM 占空比 [-]，停机或故障归 0。 */
    dpc_dq_f32_t  current_fund;             /**< 滤除高频注入后的基波 dq 电流 [A]。 */
    dpc_dq_f32_t  voltage_fund;             /**< 基波控制 dq 电压 [V]。 */
    dpc_f32_t     v_inj_d;                  /**< 本拍施加在估计 d 轴的脉冲/方波电压 [V]。 */
    dpc_f32_t     theta_e;                  /**< 融合后的控制电角度 [rad]，[0, 2π)。 */
    dpc_f32_t     omega_e;                  /**< 融合后的估计电角速度 [rad/s]。 */
    dpc_f32_t     blend_weight;             /**< SMO 融合权重 [-]，0 为纯 HFI，1 为纯 SMO。 */
    uint32_t      polarity_flipped;         /**< 极性辨识是否执行了 π 翻转（1 是，0 否）。 */
    uint32_t      state;                    /**< DPC_HFI_STATE_*。 */
    uint32_t      pwm_enable;               /**< 请求 BSP 使能 PWM（1）或封波（0）。 */
    uint32_t      faults;                   /**< 锁存故障位掩码。 */
} dpc_mc_hfi_out_f32_t;

/** HFI 全速域无感 FOC 运行实例（单写者，零动态分配）。 */
typedef struct
{
    dpc_pi_f32_t            id_pi;          /**< d 轴电流 PI。 */
    dpc_pi_f32_t            iq_pi;          /**< q 轴电流 PI。 */
    dpc_pi_f32_t            speed_pi;       /**< 速度环 PI。 */
    dpc_ato_f32_t           ato;            /**< HFI 角度跟踪观测器。 */
    dpc_smo_f32_t           smo;            /**< 中高速 SMO 观测器。 */
    dpc_deadtime_comp_f32_t deadtime;       /**< 死区补偿。 */
    dpc_fault_t             fault;          /**< 故障锁存。 */
    dpc_ab_f32_t            prev_i_ab;      /**< 上拍静止 αβ 电流 [A]。 */
    dpc_ab_f32_t            prev_di_ab;     /**< 上拍静止 αβ 电流一阶差分 [A]。 */
    dpc_ab_f32_t            prev_v_fund_ab; /**< 上拍施加的基波 αβ 电压 [V]（送 SMO）。 */
    dpc_f32_t               ld;             /**< d 轴电感 [H]。 */
    dpc_f32_t               lq;             /**< q 轴电感 [H]。 */
    dpc_f32_t               flux;           /**< 永磁磁链 [Wb]。 */
    dpc_f32_t               v_hfi;          /**< HFI 方波幅值 [V]。 */
    dpc_f32_t               inv_2k_hfi;     /**< 预计算 1 / (v_hfi * Ts * (Lq - Ld) / (Ld * Lq))。 */
    dpc_f32_t               v_pol;          /**< 极性辨识脉冲电压 [V]。 */
    dpc_f32_t               pol_margin;     /**< 极性翻转判据余量 [A]。 */
    dpc_f32_t               omega_blend_lo; /**< 融合下限电角速度 [rad/s]。 */
    dpc_f32_t               inv_blend_span; /**< 1 / (omega_blend_hi - omega_blend_lo)。 */
    dpc_f32_t               i_limit;        /**< q 轴限流 [A]。 */
    dpc_f32_t               i_trip;         /**< 过流跳闸 [A]。 */
    dpc_f32_t               bus_min;        /**< 欠压跳闸 [V]。 */
    dpc_f32_t               bus_max;        /**< 过压跳闸 [V]。 */
    dpc_f32_t               speed_limit;    /**< 机械角速度上限 [rad/s]。 */
    dpc_f32_t               guard;          /**< SVPWM 留边 [-]。 */
    dpc_f32_t               inj_sign;       /**< 当前拍注入极性（+1 或 -1）。 */
    dpc_f32_t               prev_sign;      /**< 上一拍注入极性。 */
    dpc_f32_t               blend_w;        /**< 当前平滑融合权重 [0, 1]。 */
    dpc_f32_t               pol_pos_peak;   /**< 极性辨识正向峰值电流 [A]。 */
    dpc_f32_t               pol_neg_peak;   /**< 极性辨识负向峰值电流 [A]。 */
    uint32_t                pole_pairs;     /**< 极对数。 */
    uint32_t                lock_ticks;     /**< 初始锁角拍数。 */
    uint32_t                polarity_ticks; /**< 极性辨识拍数。 */
    uint32_t                state_cnt;      /**< 当前阶段计数。 */
    uint32_t                state;          /**< 当前状态机阶段。 */
    uint32_t                has_prev;       /**< 是否已有上一拍采样。 */
    uint32_t                pol_flipped;    /**< 极性是否已翻转。 */
    uint32_t                ready;          /**< 初始化就绪。 */
    uint32_t                armed;          /**< 上拍使能状态。 */
} dpc_mc_hfi_f32_t;

/** @brief 初始化 HFI 全速域无感 FOC；失败清零实例。 */
dpc_status_t dpc_mc_hfi_init_f32(dpc_mc_hfi_f32_t *hfi, const dpc_mc_hfi_cfg_f32_t *cfg);

/** @brief 快环单拍执行高频脉振方波注入、解调跟踪、极性辨识、SMO 融合及 FOC SVPWM。
 *  @note HFI 依赖电机凸极性（Lq > Ld），实际噪声抑制、高频铜铁损温升及硬件过流保护须由系统验证。
 */
void dpc_mc_hfi_fast_step_f32(dpc_mc_hfi_f32_t *hfi, const dpc_mc_hfi_in_f32_t *in, dpc_mc_hfi_out_f32_t *out);

/** @brief 确认停机（enable=0）后清除故障锁存。 */
dpc_status_t dpc_mc_hfi_clear_f32(dpc_mc_hfi_f32_t *hfi);

#ifdef __cplusplus
}
#endif
#endif
