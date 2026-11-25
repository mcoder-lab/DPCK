/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_vsg_pcs_f32.h
 *  @brief 三相构网型逆变器 / 储能 PCS：虚拟同步机（VSG）下垂、虚拟阻抗、DSOGI-PLL 预同步与离并网切换。
 */
#ifndef DPC_VSG_PCS_F32_H
#define DPC_VSG_PCS_F32_H

#include "L1/dsp/dpc_lpf1_f32.h"
#include "L1/dsp/dpc_transform_f32.h"
#include "L1/math/dpc_angle_f32.h"
#include "L2/ctrl/controller/dpc_pi_f32.h"
#include "L2/ctrl/observer/dpc_dsogi_pll_f32.h"
#include "L2/pe/modulation/dpc_svpwm_f32.h"
#include "L2/pe/protect/dpc_fault.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 三相构网 PCS 运行模式。 */
#define DPC_VSG_MODE_ISLAND 0u
#define DPC_VSG_MODE_PRESYNC 1u
#define DPC_VSG_MODE_GRID_TIED 2u

/** 三相构网 VSG / 储能 PCS 配置参数。 */
typedef struct
{
    dpc_f32_t               ts;             /**< 快环周期 [s]，范围 [1e-6, 1e-3]。 */
    dpc_f32_t               omega_nom;      /**< 额定角频率 [rad/s]（如 2π*50 ≈ 314.159）。 */
    dpc_f32_t               omega_min;      /**< 频率下限 [rad/s]，< omega_nom。 */
    dpc_f32_t               omega_max;      /**< 频率上限 [rad/s]，> omega_nom。 */
    dpc_f32_t               v_nom;          /**< 额定相电压峰值 [V]（如 311.1 V）。 */
    dpc_f32_t               v_min;          /**< Q-V 下垂相电压峰值下限 [V]。 */
    dpc_f32_t               v_max;          /**< Q-V 下垂相电压峰值上限 [V]。 */
    dpc_f32_t               inertia_j;      /**< 虚拟转动惯量 J [kg·m²]，范围 [1e-4, 1e4]。 */
    dpc_f32_t               damping_dp;     /**< 有功-频率阻尼/下垂系数 Dp [W·s/rad]，> 0。 */
    dpc_f32_t               droop_kq;       /**< 无功-电压下垂系数 kq [V/var]，≥ 0。 */
    dpc_f32_t               virt_r;         /**< 虚拟电阻 Rv [Ohm]，≥ 0。 */
    dpc_f32_t               virt_l;         /**< 虚拟电感 Lv [H]，≥ 0。 */
    dpc_f32_t               filter_l;       /**< 逆变侧滤波电感 Lf [H]，范围 [1e-6, 1]。 */
    dpc_f32_t               power_tau;      /**< 有功/无功低通滤波时间常数 [s]，范围 [1e-4, 1]。 */
    dpc_f32_t               sync_kp_angle;  /**< 预同步相角纠偏增益 [rad/s/rad]，> 0。 */
    dpc_f32_t               sync_kp_volt;   /**< 预同步电压幅值纠偏比例 [-]，范围 [0, 1]。 */
    dpc_f32_t               sync_angle_tol; /**< 预同步合格相角差容差 [rad]，范围 (0, 0.5]。 */
    dpc_f32_t               sync_volt_tol;  /**< 预同步合格幅值差容差 [V]，范围 (0, v_nom)。 */
    uint32_t                sync_confirm;   /**< 预同步连续合格确认拍数 [10, 20000]。 */
    dpc_f32_t               bus_min;        /**< 直流母线欠压门限 [V]，≥ 1.8*v_nom。 */
    dpc_f32_t               bus_trip;       /**< 直流母线过压门限 [V]。 */
    dpc_f32_t               vac_trip;       /**< 交流过压峰值门限 [V]。 */
    dpc_f32_t               current_trip;   /**< 相电流过流保护门限 [A]。 */
    dpc_f32_t               current_limit;  /**< dq 电流内环参考限幅 [A]，< current_trip。 */
    dpc_f32_t               duty_guard;     /**< SVPWM 最小占空比留边 [-]，范围 [0, 0.1]。 */
    dpc_pi_cfg_f32_t        v_pi;           /**< dq 电压外环 PI（[V]→[A]），d/q 共享配置。 */
    dpc_pi_cfg_f32_t        i_pi;           /**< dq 电流内环 PI（[A]→[V]），d/q 共享配置。 */
    dpc_dsogi_pll_cfg_f32_t grid_pll;       /**< PCC 网侧 DSOGI 正序锁相环配置（预同步使用）。 */
} dpc_vsg_pcs_cfg_f32_t;

/** 三相构网 PCS 同拍物理量与调度指令输入。 */
typedef struct
{
    dpc_abc_f32_t v_cap;                    /**< 逆变滤波电容三相电压 [V]。 */
    dpc_abc_f32_t i_out;                    /**< 逆变侧三相电感/输出电流 [A]。 */
    dpc_abc_f32_t v_grid;                   /**< PCC 电网侧三相电压 [V]（预同步/并网有效）。 */
    dpc_f32_t     vbus;                     /**< 直流母线电压 [V]。 */
    dpc_f32_t     p_ref;                    /**< 有功功率指令 [W]（正为放电/外送，负为充电）。 */
    dpc_f32_t     q_ref;                    /**< 无功功率指令 [var]。 */
    uint32_t      mode;                     /**< DPC_VSG_MODE_ISLAND / PRESYNC / GRID_TIED。 */
    uint32_t      sample_valid;             /**< ADC 采样有效为 1。 */
    uint32_t      interlock_ok;             /**< 硬件互锁与开关柜状态正常为 1。 */
    uint32_t      enable;                   /**< 软件使能请求 0 或 1。 */
} dpc_vsg_pcs_in_f32_t;

/** 三相构网 PCS 调制、频率/功率观测与预同步输出。 */
typedef struct
{
    dpc_abc_f32_t duty;                     /**< 三相 SVPWM 占空比 [-]，故障或停机归 0。 */
    dpc_f32_t     omega;                    /**< VSG 虚拟转子角频率 [rad/s]。 */
    dpc_f32_t     theta;                    /**< VSG 内部电角度 [rad]，范围 [0, 2π)。 */
    dpc_f32_t     v_mag_ref;                /**< Q-V 下垂后的内部电动势峰值 [V]。 */
    dpc_f32_t     p_meas;                   /**< 滤波后三相有功功率 [W]。 */
    dpc_f32_t     q_meas;                   /**< 滤波后三相无功功率 [var]。 */
    dpc_f32_t     sync_angle_err;           /**< 预同步相角差（电网 - 本机）[rad]。 */
    dpc_f32_t     sync_volt_err;            /**< 预同步幅值差（电网 - 本机）[V]。 */
    uint32_t      sync_ready;               /**< 预同步就绪标志（满足并网合闸条件为 1）。 */
    uint32_t      pwm_enable;               /**< 请求 BSP 使能 PWM（1）或封波（0）。 */
    uint32_t      faults;                   /**< 锁存故障位掩码。 */
} dpc_vsg_pcs_out_f32_t;

/** 三相构网 PCS 运行实例（单写者，零动态分配）。 */
typedef struct
{
    dpc_pi_f32_t        vd_pi;              /**< d 轴电压外环 PI。 */
    dpc_pi_f32_t        vq_pi;              /**< q 轴电压外环 PI。 */
    dpc_pi_f32_t        id_pi;              /**< d 轴电流内环 PI。 */
    dpc_pi_f32_t        iq_pi;              /**< q 轴电流内环 PI。 */
    dpc_lpf1_f32_t      p_lpf;              /**< 有功功率一阶低通。 */
    dpc_lpf1_f32_t      q_lpf;              /**< 无功功率一阶低通。 */
    dpc_dsogi_pll_f32_t grid_pll;           /**< PCC 网侧正序锁相环。 */
    dpc_fault_t         fault;              /**< 故障锁存。 */
    dpc_f32_t           ts;                 /**< 快环周期 [s]。 */
    dpc_f32_t           omega_nom;          /**< 额定角频率 [rad/s]。 */
    dpc_f32_t           omega_min;          /**< 频率下限 [rad/s]。 */
    dpc_f32_t           omega_max;          /**< 频率上限 [rad/s]。 */
    dpc_f32_t           v_nom;              /**< 额定相电压峰值 [V]。 */
    dpc_f32_t           inv_v_nom;          /**< 1 / v_nom。 */
    dpc_f32_t           v_min;              /**< 下垂电压下限 [V]。 */
    dpc_f32_t           v_max;              /**< 下垂电压上限 [V]。 */
    dpc_f32_t           inv_j_omega;        /**< 1 / (J * omega_nom) 预计算。 */
    dpc_f32_t           damping_dp;         /**< 阻尼系数 Dp。 */
    dpc_f32_t           droop_kq;           /**< 无功下垂系数 kq。 */
    dpc_f32_t           virt_r;             /**< 虚拟电阻 [Ohm]。 */
    dpc_f32_t           virt_x;             /**< 虚拟电抗 omega_nom * Lv [Ohm]。 */
    dpc_f32_t           filter_l;           /**< 滤波电感 [H]。 */
    dpc_f32_t           sync_kp_angle;      /**< 预同步相角纠偏增益。 */
    dpc_f32_t           sync_kp_volt;       /**< 预同步电压纠偏比例。 */
    dpc_f32_t           sync_angle_tol;     /**< 预同步相角容差 [rad]。 */
    dpc_f32_t           sync_volt_tol;      /**< 预同步幅值容差 [V]。 */
    dpc_f32_t           bus_min;            /**< 直流母线欠压 [V]。 */
    dpc_f32_t           bus_trip;           /**< 直流母线过压 [V]。 */
    dpc_f32_t           vac_trip;           /**< 交流过压 [V]。 */
    dpc_f32_t           i_trip;             /**< 相电流过流 [A]。 */
    dpc_f32_t           i_limit;            /**< 电流内环参考限幅 [A]。 */
    dpc_f32_t           guard;              /**< SVPWM 最小占空比。 */
    dpc_f32_t           omega;              /**< 当前虚拟角频率 [rad/s]。 */
    dpc_f32_t           theta;              /**< 当前内部电角度 [rad]。 */
    uint32_t            sync_confirm;       /**< 预同步连续确认拍数。 */
    uint32_t            sync_cnt;           /**< 当前连续预同步计数。 */
    uint32_t            grid_connected;     /**< 已通过实时预同步校验进入并网态标志。 */
    uint32_t            ready;              /**< 初始化就绪。 */
    uint32_t            armed;              /**< 上拍使能状态。 */
} dpc_vsg_pcs_f32_t;

/** @brief 初始化三相构网 VSG / 储能 PCS；失败清零实例。 */
dpc_status_t dpc_vsg_pcs_init_f32(dpc_vsg_pcs_f32_t *pcs, const dpc_vsg_pcs_cfg_f32_t *cfg);

/** @brief 快环单拍执行 VSG 摇摆方程、下垂、虚拟阻抗、预同步及双环 SVPWM。
 *  @note 同期合闸接触器控制、防孤岛与并网合规认证必须由外部硬件与保护继电器独立保证。
 */
void dpc_vsg_pcs_fast_step_f32(dpc_vsg_pcs_f32_t *pcs, const dpc_vsg_pcs_in_f32_t *in, dpc_vsg_pcs_out_f32_t *out);

/** @brief 停机确认后清除故障锁存。 */
dpc_status_t dpc_vsg_pcs_clear_f32(dpc_vsg_pcs_f32_t *pcs);

#ifdef __cplusplus
}
#endif
#endif
