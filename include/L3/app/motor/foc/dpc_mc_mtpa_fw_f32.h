/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_mc_mtpa_fw_f32.h
 *  @brief 凸极永磁同步电机（IPMSM）最大转矩电流比（MTPA）、电压圆弱磁扩速与双模过调制控制。
 */
#ifndef DPC_MC_MTPA_FW_F32_H
#define DPC_MC_MTPA_FW_F32_H

#include "L1/dsp/dpc_transform_f32.h"
#include "L1/math/dpc_angle_f32.h"
#include "L1/math/dpc_fastmath_f32.h"
#include "L2/ctrl/controller/dpc_pi_f32.h"
#include "L2/pe/modulation/dpc_deadtime_comp_f32.h"
#include "L2/pe/modulation/dpc_overmod_f32.h"
#include "L2/pe/modulation/dpc_svpwm_f32.h"
#include "L2/pe/protect/dpc_fault.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 运行模式：0 速度外环模式，1 直接电流幅值（转矩）模式。 */
#define DPC_MTPA_MODE_SPEED 0u
#define DPC_MTPA_MODE_TORQUE 1u

/** IPMSM MTPA + 弱磁扩速 + 过调制配置参数。 */
typedef struct
{
    dpc_pi_cfg_f32_t      id_pi;         /**< d 轴电流内环 PI（[A]→[V]），ts 须等于快环周期。 */
    dpc_pi_cfg_f32_t      iq_pi;         /**< q 轴电流内环 PI（[A]→[V]），ts 须等于快环周期。 */
    dpc_pi_cfg_f32_t      fw_pi;         /**< 弱磁电压外环 PI（[V]→[A]），ts 须等于快环周期。 */
    dpc_pi_cfg_f32_t      speed_pi;      /**< 机械角速度外环 PI（[rad/s]→[A]），慢环调用。 */
    dpc_overmod_cfg_f32_t overmod;       /**< Holtz 双模空间矢量过调制配置。 */
    dpc_f32_t             ts;            /**< 快环周期 [s]，范围 [1e-6, 1e-3]。 */
    dpc_f32_t             ld;            /**< d 轴电感 [H]，> 0 且 ≤ 1。 */
    dpc_f32_t             lq;            /**< q 轴电感 [H]，≥ ld 且 ≤ 1。 */
    dpc_f32_t             flux;          /**< 永磁磁链 ψf [Wb]，> 0 且 ≤ 5。 */
    uint32_t              pole_pairs;    /**< 电机极对数 [1, 128]。 */
    dpc_f32_t             i_max;         /**< 最大允许定子合成电流幅值 [A]，> 0。 */
    dpc_f32_t             id_fw_min;     /**< 弱磁最大去磁 d 轴电流下限 [A]，范围 [-i_max, 0]。 */
    dpc_f32_t             fw_v_ratio;    /**< 弱磁启控电压圆与母线电压比 [-]，范围 [0.40, 0.62]。 */
    dpc_f32_t             i_trip;        /**< 相电流硬件级软件备份过流门限 [A]，> i_max。 */
    dpc_f32_t             bus_min;       /**< 直流母线欠压保护门限 [V]，> 0。 */
    dpc_f32_t             bus_max;       /**< 直流母线过压保护门限 [V]，> bus_min。 */
    dpc_f32_t             speed_limit;   /**< 机械角速度指令限幅 [rad/s]，> 0。 */
    dpc_f32_t             duty_guard;    /**< SVPWM 最小占空比留边 [-]，范围 [0, 0.15]。 */
    dpc_f32_t             dead_fraction; /**< 死区时间占 PWM 周期比例 [-]，范围 [0, 0.1]。 */
    dpc_f32_t             dead_band;     /**< 死区补偿过零半宽 [A]，≥ 0。 */
} dpc_mc_mtpa_fw_cfg_f32_t;

/** IPMSM MTPA + 弱磁快环单拍输入。 */
typedef struct
{
    dpc_abc_f32_t currents;              /**< 同拍三相相电流 [A]。 */
    dpc_f32_t     theta_e;               /**< 实测或观测电角度 [rad]。 */
    dpc_f32_t     omega_m;               /**< 实测或观测机械角速度 [rad/s]。 */
    dpc_f32_t     vdc;                   /**< 同拍直流母线电压 [V]。 */
    dpc_f32_t     is_cmd;                /**< 转矩模式下的有符号定子电流幅值指令 [A]。 */
    uint32_t      mode;                  /**< DPC_MTPA_MODE_SPEED 或 DPC_MTPA_MODE_TORQUE。 */
    uint32_t      sample_valid;          /**< ADC/角度采样有效为 1。 */
    uint32_t      interlock_ok;          /**< 硬件互锁与驱动门极正常为 1。 */
    uint32_t      enable;                /**< 软件使能 0 或 1。 */
} dpc_mc_mtpa_fw_in_f32_t;

/** IPMSM MTPA + 弱磁快环输出。 */
typedef struct
{
    dpc_abc_f32_t duty;                  /**< 三相 PWM 占空比 [-]，故障或停机归 0。 */
    dpc_dq_f32_t  current_dq;            /**< 实测 d/q 轴电流 [A]。 */
    dpc_dq_f32_t  ref_dq;                /**< MTPA 与弱磁合成后的 d/q 电流参考 [A]。 */
    dpc_dq_f32_t  voltage_dq;            /**< 施加的 d/q 电压矢量 [V]。 */
    dpc_f32_t     id_mtpa;               /**< 纯 MTPA 分配的 d 轴电流分量 [A]。 */
    dpc_f32_t     id_fw;                 /**< 弱磁环附加的去磁 d 轴电流分量 [A]（≤ 0）。 */
    dpc_f32_t     torque_est;            /**< 电磁转矩估计（含磁阻转矩）[N·m]。 */
    dpc_f32_t     mod_index;             /**< 过调制器生效调制比 [-]。 */
    uint32_t      overmod_region;        /**< DPC_OVERMOD_LINEAR / MODE1 / MODE2 / SIXSTEP。 */
    uint32_t      fw_active;             /**< 弱磁环已介入（id_fw < -0.05 A）时为 1。 */
    uint32_t      pwm_enable;            /**< 请求 BSP 使能 PWM（1）或封波（0）。 */
    uint32_t      faults;                /**< 锁存故障位掩码。 */
} dpc_mc_mtpa_fw_out_f32_t;

/** IPMSM MTPA + 弱磁运行实例（单写者，零动态分配）。 */
typedef struct
{
    dpc_pi_f32_t            id_pi;       /**< d 轴电流 PI。 */
    dpc_pi_f32_t            iq_pi;       /**< q 轴电流 PI。 */
    dpc_pi_f32_t            fw_pi;       /**< 弱磁电压外环 PI。 */
    dpc_pi_f32_t            speed_pi;    /**< 慢速速度外环 PI。 */
    dpc_overmod_f32_t       overmod;     /**< 双模过调制实例。 */
    dpc_deadtime_comp_f32_t deadtime;    /**< 死区补偿实例。 */
    dpc_fault_t             fault;       /**< 故障锁存。 */
    dpc_f32_t               ld;          /**< d 轴电感 [H]。 */
    dpc_f32_t               lq;          /**< q 轴电感 [H]。 */
    dpc_f32_t               flux;        /**< 永磁磁链 [Wb]。 */
    dpc_f32_t               mtpa_a;      /**< 预计算 ψf / (4 * (Lq - Ld)) [A]，隐极机为 0。 */
    dpc_f32_t               i_max;       /**< 最大定子电流幅值 [A]。 */
    dpc_f32_t               id_fw_min;   /**< 去磁电流下限 [A]。 */
    dpc_f32_t               fw_v_ratio;  /**< 弱磁电压比 [-]。 */
    dpc_f32_t               i_trip;      /**< 过流跳闸 [A]。 */
    dpc_f32_t               bus_min;     /**< 欠压跳闸 [V]。 */
    dpc_f32_t               bus_max;     /**< 过压跳闸 [V]。 */
    dpc_f32_t               speed_limit; /**< 机械角速度上限 [rad/s]。 */
    dpc_f32_t               guard;       /**< SVPWM 最小占空比留边 [-]。 */
    dpc_f32_t               is_speed;    /**< 慢环输出的电流幅值指令 [A]。 */
    dpc_f32_t               id_fw;       /**< 上拍生效的弱磁去磁电流分量 [A]（≤ 0）。 */
    dpc_f32_t               omega_m_fb;  /**< 快环更新的最新机械角速度 [rad/s]。 */
    uint32_t                pole_pairs;  /**< 极对数。 */
    uint32_t                salient;     /**< 是否为凸极机（Lq > Ld + 1e-7）。 */
    uint32_t                ready;       /**< 初始化就绪。 */
    uint32_t                armed;       /**< 上拍使能状态。 */
} dpc_mc_mtpa_fw_f32_t;

/** @brief 初始化 IPMSM MTPA + 弱磁 + 过调制驱动器；失败清零实例。 */
dpc_status_t dpc_mc_mtpa_fw_init_f32(dpc_mc_mtpa_fw_f32_t *motor, const dpc_mc_mtpa_fw_cfg_f32_t *cfg);

/** @brief 慢环速度外环计算（仅在 DPC_MTPA_MODE_SPEED 下使用）；不得与快环并发写。
 *  @note 跨率共享字段（is_speed / omega_m_fb）遵循同核分频契约；
 *        多核并发场景须通过外部同步或 dpc_param_shadow 隔离。
 */
void dpc_mc_mtpa_fw_slow_step_f32(dpc_mc_mtpa_fw_f32_t *motor, dpc_f32_t omega_m_ref);

/** @brief 快环单拍执行 MTPA 分配、电压圆闭环弱磁、dq 解耦电流环、过调制与 SVPWM。
 *  @note 弱磁高速区失控反电势泄放（ASC/主动短路保护）与硬件过流封波必须由外部硬件独立保证。
 */
void dpc_mc_mtpa_fw_fast_step_f32(dpc_mc_mtpa_fw_f32_t *motor, const dpc_mc_mtpa_fw_in_f32_t *in,
                                  dpc_mc_mtpa_fw_out_f32_t *out);

/** @brief 确认停机（enable=0）后清除故障锁存。 */
dpc_status_t dpc_mc_mtpa_fw_clear_f32(dpc_mc_mtpa_fw_f32_t *motor);

#ifdef __cplusplus
}
#endif
#endif
