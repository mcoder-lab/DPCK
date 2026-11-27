/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_afe_3ph_f32.h
 *  @brief 三相两电平双向 PWM 整流器 / 有源前端（AFE）：SRF-PLL、母线外环、dq 解耦电流内环与 SVPWM 四象限回馈。
 */
#ifndef DPC_AFE_3PH_F32_H
#define DPC_AFE_3PH_F32_H

#include "L1/dsp/dpc_transform_f32.h"
#include "L2/ctrl/controller/dpc_pi_f32.h"
#include "L2/ctrl/observer/dpc_srf_pll_f32.h"
#include "L2/pe/modulation/dpc_svpwm_f32.h"
#include "L2/pe/protect/dpc_fault.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 三相两电平双向 AFE 配置参数。 */
typedef struct
{
    dpc_srf_pll_cfg_f32_t pll;                 /**< 三相 SRF-PLL 配置，ts 须等于快环周期。 */
    dpc_pi_cfg_f32_t      vbus_pi;             /**< 直流母线电压外环 PI（[V]→[A]），支持双向正负输出。 */
    dpc_pi_cfg_f32_t      id_pi;               /**< d 轴有功电流内环 PI（[A]→[V]）。 */
    dpc_pi_cfg_f32_t      iq_pi;               /**< q 轴无功电流内环 PI（[A]→[V]）。 */
    dpc_f32_t             ts;                  /**< 快环周期 [s]，范围 [1e-6, 1e-3]。 */
    dpc_f32_t             grid_nominal;        /**< 额定相电压峰值 [V]（如 380Vrms 线电压对应 311.1 V）。 */
    dpc_f32_t             grid_min;            /**< 允许运行最低相电压峰值 [V]。 */
    dpc_f32_t             grid_max;            /**< 允许运行最高相电压峰值 [V]。 */
    dpc_f32_t             bus_min;             /**< 直流母线欠压门限 [V]，≥ 1.75*grid_nominal。 */
    dpc_f32_t             bus_trip;            /**< 直流母线过压门限 [V]，> bus_min。 */
    dpc_f32_t             current_limit_rect;  /**< 正向整流 d 轴电流上限 [A]，> 0。 */
    dpc_f32_t             current_limit_regen; /**< 能量回馈 d 轴电流幅值上限 [A]，≥ 0（0 表示单向）。 */
    dpc_f32_t             iq_limit;            /**< 无功 q 轴电流幅值上限 [A]，≥ 0。 */
    dpc_f32_t             current_trip;        /**< 三相电感过流跳闸门限 [A]，> max(rect, regen)。 */
    dpc_f32_t             v_ref_slew;          /**< 母线电压给定斜坡速率 [V/s]，> 0。 */
    dpc_f32_t             line_l;              /**< 网侧滤波电感 L [H]，范围 [1e-6, 1]。 */
    dpc_f32_t             duty_guard;          /**< SVPWM 最小占空比留边 [-]，范围 [0, 0.1]。 */
    dpc_f32_t             lock_tol;            /**< PLL 锁定 q 轴误差门限 [0.005, 0.2]。 */
    uint32_t              lock_samples;        /**< PLL 连续锁定拍数 [10, 20000]。 */
} dpc_afe_3ph_cfg_f32_t;

/** 三相两电平双向 AFE 同拍采样与调度输入。 */
typedef struct
{
    dpc_abc_f32_t grid_v;                      /**< 三相电网相电压 [V]。 */
    dpc_abc_f32_t current;                     /**< 三相网侧电感电流 [A]（电网流入整流器为正，回馈电网为负）。 */
    dpc_f32_t     v_dc;                        /**< 直流母线电压 [V]。 */
    dpc_f32_t     v_dc_ref;                    /**< 直流母线目标电压 [V]。 */
    dpc_f32_t     iq_ref;                      /**< 无功电流参考 [A]（单位功率因数置 0）。 */
    uint32_t      sample_valid;                /**< ADC 有效为 1。 */
    uint32_t      grid_valid;                  /**< 外部电网与预充继电器闭合许可为 1。 */
    uint32_t      interlock_ok;                /**< 硬件互锁正常为 1。 */
    uint32_t      enable;                      /**< 软件使能 0 或 1。 */
} dpc_afe_3ph_in_f32_t;

/** 三相两电平双向 AFE 输出（SVPWM 占空比、功率流方向与监控量）。 */
typedef struct
{
    dpc_abc_f32_t duty_abc;                    /**< 三相上桥臂 SVPWM 占空比 [-]，故障归 0。 */
    dpc_dq_f32_t  current_dq;                  /**< 同步旋转坐标系实测电流 [A]。 */
    dpc_f32_t     id_ref;                      /**< 外环有功电流参考 [A]（正=整流，负=回馈）。 */
    dpc_f32_t     theta;                       /**< SRF-PLL 估计电网电角度 [rad]。 */
    dpc_f32_t     omega;                       /**< SRF-PLL 估计角频率 [rad/s]。 */
    dpc_f32_t     active_p;                    /**< 三相基波有功功率 [W]（正=吸收，负=回馈电网）。 */
    dpc_f32_t     reactive_q;                  /**< 三相基波无功功率 [var]。 */
    uint32_t      regen_active;                /**< 能量回馈状态标志（active_p < 0 时为 1）。 */
    uint32_t      locked;                      /**< PLL 锁定标志（1 已锁定）。 */
    uint32_t      pwm_enable;                  /**< 请求 BSP 使能三相六管 PWM（1）或封波（0）。 */
    uint32_t      faults;                      /**< 锁存故障位掩码。 */
} dpc_afe_3ph_out_f32_t;

/** 三相两电平双向 AFE 运行实例（单写者，零动态分配）。 */
typedef struct
{
    dpc_srf_pll_f32_t pll;                     /**< SRF-PLL 状态。 */
    dpc_pi_f32_t      vbus_pi;                 /**< 母线电压外环 PI。 */
    dpc_pi_f32_t      id_pi;                   /**< d 轴电流内环 PI。 */
    dpc_pi_f32_t      iq_pi;                   /**< q 轴电流内环 PI。 */
    dpc_fault_t       fault;                   /**< 故障锁存。 */
    dpc_f32_t         inv_grid;                /**< 1 / grid_nominal。 */
    dpc_f32_t         grid_min;                /**< 网压低限 [V]。 */
    dpc_f32_t         grid_max;                /**< 网压高限 [V]。 */
    dpc_f32_t         bus_min;                 /**< 母线欠压门限 [V]。 */
    dpc_f32_t         bus_trip;                /**< 母线过压门限 [V]。 */
    dpc_f32_t         current_limit_rect;      /**< 正向整流电流上限 [A]。 */
    dpc_f32_t         current_limit_regen;     /**< 反向回馈电流上限 [A]。 */
    dpc_f32_t         iq_limit;                /**< 无功电流限幅 [A]。 */
    dpc_f32_t         current_trip;            /**< 过流跳闸 [A]。 */
    dpc_f32_t         v_ref_step;              /**< 母线斜坡每拍最大步长 [V]。 */
    dpc_f32_t         line_l;                  /**< 滤波电感 [H]。 */
    dpc_f32_t         guard;                   /**< SVPWM 留边 [-]。 */
    dpc_f32_t         lock_tol;                /**< PLL 锁定容差。 */
    dpc_f32_t         v_ref_track;             /**< 斜坡跟踪中的母线给定 [V]。 */
    uint32_t          lock_samples;            /**< 连续锁定拍数要求。 */
    uint32_t          lock_count;              /**< 当前连续锁定拍数。 */
    uint32_t          unlock_count;            /**< 失锁防抖计数。 */
    uint32_t          was_locked;              /**< 上拍锁定标志。 */
    uint32_t          ready;                   /**< 初始化就绪。 */
    uint32_t          armed;                   /**< 运行使能已观察。 */
} dpc_afe_3ph_f32_t;

/** @brief 初始化三相两电平双向 AFE 控制器，参数非法时清零实例。 */
dpc_status_t dpc_afe_3ph_init_f32(dpc_afe_3ph_f32_t *afe, const dpc_afe_3ph_cfg_f32_t *cfg);

/** @brief 三相双向 AFE 快环单拍执行（SRF-PLL + 双向母线外环 + dq 解耦 + SVPWM）。 */
void dpc_afe_3ph_fast_step_f32(dpc_afe_3ph_f32_t *afe, const dpc_afe_3ph_in_f32_t *in, dpc_afe_3ph_out_f32_t *out);

/** @brief 停机确认（enable=0）后清除 AFE 故障锁存。 */
dpc_status_t dpc_afe_3ph_clear_f32(dpc_afe_3ph_f32_t *afe);

#ifdef __cplusplus
}
#endif
#endif
