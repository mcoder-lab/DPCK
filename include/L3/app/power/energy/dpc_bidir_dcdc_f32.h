/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_bidir_dcdc_f32.h
 *  @brief 双向充放电同步 Buck/Boost DC-DC：单连续占空比过零无扰切换、恒流/高压稳压/低压恒压三模式与功率限幅。
 */
#ifndef DPC_BIDIR_DCDC_F32_H
#define DPC_BIDIR_DCDC_F32_H

#include "L2/ctrl/controller/dpc_pi_f32.h"
#include "L2/ctrl/ref/dpc_ramp_f32.h"
#include "L2/pe/protect/dpc_fault.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 双向 DC-DC 运行模式。 */
#define DPC_BIDIR_MODE_CURRENT 0u
#define DPC_BIDIR_MODE_HV_REG 1u
#define DPC_BIDIR_MODE_LV_REG 2u

/** 双向 DC-DC 功率流向状态。 */
#define DPC_BIDIR_FLOW_IDLE 0u
#define DPC_BIDIR_FLOW_CHARGE 1u
#define DPC_BIDIR_FLOW_DISCHARGE 2u

/** 双向同步半桥 Buck/Boost DC-DC 配置参数。 */
typedef struct
{
    dpc_f32_t        ts;              /**< 快环周期 [s]，范围 [1e-6, 1e-3]。 */
    dpc_f32_t        hv_min;          /**< 高压母线欠压保护门限 [V]，> 0。 */
    dpc_f32_t        hv_trip;         /**< 高压母线过压保护门限 [V]，> hv_min。 */
    dpc_f32_t        lv_min;          /**< 低压端口欠压保护门限 [V]，> 0 且 < hv_min。 */
    dpc_f32_t        lv_trip;         /**< 低压端口过压保护门限 [V]，> lv_min 且 ≤ hv_trip。 */
    dpc_f32_t        i_charge_max;    /**< 最大正电流（HV→LV 充电）[A]，> 0。 */
    dpc_f32_t        i_discharge_max; /**< 最大负电流幅值（LV→HV 放电）[A]，> 0。 */
    dpc_f32_t        i_trip;          /**< 双向电感过流保护门限 [A]，> max(充,放)。 */
    dpc_f32_t        p_charge_max;    /**< 最大充电功率上限 [W]，> 0。 */
    dpc_f32_t        p_discharge_max; /**< 最大放电功率上限 [W]，> 0。 */
    dpc_f32_t        i_slew;          /**< 电流参考变化率上限 [A/s]，> 0。 */
    dpc_f32_t        duty_min;        /**< 上管最小占空比 [-]，范围 [0, 0.2]。 */
    dpc_f32_t        duty_max;        /**< 上管最大占空比 [-]，范围 [0.5, 0.98]。 */
    dpc_pi_cfg_f32_t i_pi;            /**< 电流内环 PI（[A]→[V]），ts 须等于快环周期。 */
    dpc_pi_cfg_f32_t v_hv_pi;         /**< 高压母线外环 PI（[V]→[A]），ts 须等于快环周期。 */
    dpc_pi_cfg_f32_t v_lv_pi;         /**< 低压端口外环 PI（[V]→[A]），ts 须等于快环周期。 */
} dpc_bidir_dcdc_cfg_f32_t;

/** 双向 DC-DC 单拍采样与调度输入。 */
typedef struct
{
    dpc_f32_t v_hv;                   /**< 高压母线实测电压 [V]。 */
    dpc_f32_t v_lv;                   /**< 低压电池/储能实测电压 [V]。 */
    dpc_f32_t i_l;                    /**< 低压侧电感电流 [A]（正为 HV→LV 充电，负为 LV→HV 放电）。 */
    dpc_f32_t i_ref;                  /**< 恒流模式电流指令 [A]（带符号）。 */
    dpc_f32_t v_hv_ref;               /**< 高压稳压模式电压指令 [V]。 */
    dpc_f32_t v_lv_ref;               /**< 低压稳压模式电压指令 [V]。 */
    uint32_t  mode;                   /**< DPC_BIDIR_MODE_CURRENT / HV_REG / LV_REG。 */
    uint32_t  sample_valid;           /**< ADC 采样有效为 1。 */
    uint32_t  interlock_ok;           /**< 硬件互锁与预充接触器正常为 1。 */
    uint32_t  enable;                 /**< 软件使能 0 或 1。 */
} dpc_bidir_dcdc_in_f32_t;

/** 双向 DC-DC 互补半桥占空比、功率与流向输出。 */
typedef struct
{
    dpc_f32_t duty_high;              /**< 同步半桥上管（Buck 管）占空比 [-]。 */
    dpc_f32_t duty_low;               /**< 同步半桥下管（Boost 管）占空比 [-]，由 BSP 加死区。 */
    dpc_f32_t i_ref_active;           /**< 经功率/电流限幅及斜坡后的有效电流参考 [A]。 */
    dpc_f32_t power_lv;               /**< 低压端口瞬时功率 v_lv * i_l [W]（正充负放）。 */
    uint32_t  flow_dir;               /**< DPC_BIDIR_FLOW_IDLE / CHARGE / DISCHARGE。 */
    uint32_t  pwm_enable;             /**< 请求 BSP 使能 PWM（1）或封波（0）。 */
    uint32_t  faults;                 /**< 锁存故障位掩码。 */
} dpc_bidir_dcdc_out_f32_t;

/** 双向 DC-DC 运行实例（单写者，零动态分配）。 */
typedef struct
{
    dpc_pi_f32_t   i_pi;              /**< 电感电流内环 PI。 */
    dpc_pi_f32_t   v_hv_pi;           /**< 高压母线外环 PI。 */
    dpc_pi_f32_t   v_lv_pi;           /**< 低压端外环 PI。 */
    dpc_ramp_f32_t i_ramp;            /**< 电流参考斜坡。 */
    dpc_fault_t    fault;             /**< 故障锁存。 */
    dpc_f32_t      hv_min;            /**< 高压欠压 [V]。 */
    dpc_f32_t      hv_trip;           /**< 高压过压 [V]。 */
    dpc_f32_t      lv_min;            /**< 低压欠压 [V]。 */
    dpc_f32_t      lv_trip;           /**< 低压过压 [V]。 */
    dpc_f32_t      i_chg_max;         /**< 充电限流 [A]。 */
    dpc_f32_t      i_dis_max;         /**< 放电限流幅值 [A]。 */
    dpc_f32_t      i_trip;            /**< 过流跳闸 [A]。 */
    dpc_f32_t      p_chg_max;         /**< 充电限功 [W]。 */
    dpc_f32_t      p_dis_max;         /**< 放电限功 [W]。 */
    dpc_f32_t      duty_min;          /**< 上管最小占空比。 */
    dpc_f32_t      duty_max;          /**< 上管最大占空比。 */
    dpc_f32_t      last_i_ref;        /**< 上拍有效电流参考（用于模式无扰切换）。 */
    uint32_t       last_mode;         /**< 上拍运行模式。 */
    uint32_t       ready;             /**< 初始化就绪。 */
    uint32_t       armed;             /**< 上拍使能状态。 */
} dpc_bidir_dcdc_f32_t;

/** @brief 初始化双向 DC-DC 控制器；参数非法时清零实例。 */
dpc_status_t dpc_bidir_dcdc_init_f32(dpc_bidir_dcdc_f32_t *dc, const dpc_bidir_dcdc_cfg_f32_t *cfg);

/** @brief 快环单拍执行模式无扰切换、功率限幅、电流内环及统一连续半桥占空比调制。
 *  @note 上下管硬件死区、防直通互锁与快速过流封波（Trip Zone）必须由外部硬件独立保证。
 */
void dpc_bidir_dcdc_fast_step_f32(dpc_bidir_dcdc_f32_t *dc, const dpc_bidir_dcdc_in_f32_t *in,
                                  dpc_bidir_dcdc_out_f32_t *out);

/** @brief 确认停机（enable=0）后清除故障锁存。 */
dpc_status_t dpc_bidir_dcdc_clear_f32(dpc_bidir_dcdc_f32_t *dc);

#ifdef __cplusplus
}
#endif
#endif
