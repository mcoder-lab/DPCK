/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_psfb_f32.h
 *  @brief 移相全桥隔离 DC-DC（PSFB）：移相双环控制、软启动、轻载 Burst 门控与故障锁存。
 */
#ifndef DPC_PSFB_F32_H
#define DPC_PSFB_F32_H

#include "L2/ctrl/controller/dpc_pi_f32.h"
#include "L2/ctrl/ref/dpc_softstart_f32.h"
#include "L2/pe/modulation/dpc_burst_f32.h"
#include "L2/pe/protect/dpc_fault.h"

#ifdef __cplusplus
extern "C" {
#endif

/** PSFB 配置参数：外环电压 PI 输出电流参考，内环输出有效占空比 d_eff ∈ [0, d_eff_max]。 */
typedef struct
{
    dpc_f32_t           ts;            /**< 快环周期 [s]，范围 [1e-6, 1e-3]。 */
    dpc_f32_t           slew;          /**< 输出电压软启动斜率 [V/s]，范围 (0, 1e6]。 */
    dpc_f32_t           v_in_min;      /**< 一次侧直流欠压门限 [V]，≥ 1e-3。 */
    dpc_f32_t           v_in_max;      /**< 一次侧直流过压门限 [V]，> v_in_min 且 ≤ 1e6。 */
    dpc_f32_t           v_out_trip;    /**< 二次侧输出过压门限 [V]，范围 (0, 1e6]。 */
    dpc_f32_t           i_pri_trip;    /**< 一次侧过流保护门限 [A]，范围 (0, 1e6]。 */
    dpc_f32_t           i_out_trip;    /**< 输出滤波电感过流门限 [A]，范围 (0, 1e6]。 */
    dpc_f32_t           duty_eff_max;  /**< 最大有效占空比 [-]，范围 (0.1, 0.90]。 */
    dpc_f32_t           burst_ref_max; /**< 用于归一化轻载 Burst 负载比的电流参考满度 [A]，> 0。 */
    uint32_t            burst_enable;  /**< 启用轻载 Burst 为 1，禁用为 0。 */
    dpc_burst_cfg_f32_t burst;         /**< 轻载 Burst 迟滞与驻留参数（burst_enable=1 时校验）。 */
    dpc_pi_cfg_f32_t    outer;         /**< 电压外环 PI（[V]→输出电感电流参考 [A]），限幅含 0。 */
    dpc_pi_cfg_f32_t    inner;         /**< 电流内环 PI（[A]→有效占空比 d_eff），限幅在 [0, duty_eff_max]。 */
} dpc_psfb_cfg_f32_t;

/** PSFB 同拍物理量与安全互锁输入。 */
typedef struct
{
    dpc_f32_t vin;                     /**< 一次侧母线电压 [V]。 */
    dpc_f32_t vout;                    /**< 二次侧输出电压 [V]。 */
    dpc_f32_t i_pri;                   /**< 一次侧变压器峰值/采样电流 [A]。 */
    dpc_f32_t i_out;                   /**< 二次侧滤波电感电流 [A]。 */
    dpc_f32_t reference;               /**< 目标输出电压 [V]，范围 [0, v_out_trip)。 */
    uint32_t  sample_valid;            /**< ADC 采样有效为 1。 */
    uint32_t  interlock_ok;            /**< 隔离驱动/硬件互锁正常为 1。 */
    uint32_t  enable;                  /**< 软件运行请求 0 或 1。 */
} dpc_psfb_in_f32_t;

/** PSFB 单拍移相指令输出：超前桥臂相位固定 0，滞后桥臂相对相位 = 0.5 * effective_duty。 */
typedef struct
{
    dpc_f32_t effective_duty;          /**< 等效传递占空比 [-]，范围 [0, duty_eff_max]。 */
    dpc_f32_t leading_phase;           /**< 超前桥臂周期起点，固定 0。 */
    dpc_f32_t lagging_phase;           /**< 滞后桥臂周期移相 [0, 0.45] 周期（对应 0°..162°）。 */
    dpc_f32_t leg_duty;                /**< 两桥臂方波占空比（运行时 0.5，停机 0）。 */
    dpc_f32_t ramp_ref;                /**< 软启动电压参考 [V]。 */
    dpc_f32_t current_ref;             /**< 当前电流参考 [A]。 */
    uint32_t  burst_gate;              /**< 轻载 Burst 门控许可（1 运行，0 休眠）。 */
    uint32_t  pwm_enable;              /**< 请求 BSP 使能 PWM（1）或封波（0）。 */
    uint32_t  faults;                  /**< 锁存故障位掩码。 */
} dpc_psfb_out_f32_t;

/** PSFB 运行实例（单写者，零动态分配）。 */
typedef struct
{
    dpc_pi_f32_t        outer;         /**< 电压外环 PI。 */
    dpc_pi_f32_t        inner;         /**< 电流内环 PI。 */
    dpc_softstart_f32_t start;         /**< 软启动。 */
    dpc_burst_f32_t     burst;         /**< 轻载 Burst 门控器。 */
    dpc_fault_t         fault;         /**< 故障锁存。 */
    dpc_f32_t           v_in_min;      /**< 一次侧欠压门限 [V]。 */
    dpc_f32_t           v_in_max;      /**< 一次侧过压门限 [V]。 */
    dpc_f32_t           v_out_trip;    /**< 输出过压门限 [V]。 */
    dpc_f32_t           i_pri_trip;    /**< 一次侧过流门限 [A]。 */
    dpc_f32_t           i_out_trip;    /**< 输出过流门限 [A]。 */
    dpc_f32_t           d_eff_max;     /**< 最大有效占空比。 */
    dpc_f32_t           inv_burst_max; /**< 1 / burst_ref_max。 */
    uint32_t            burst_enable;  /**< Burst 功能开关。 */
    uint32_t            ready;         /**< 初始化就绪。 */
    uint32_t            armed;         /**< 上拍使能状态。 */
} dpc_psfb_f32_t;

/** @brief 初始化 PSFB 控制器与保护边界；失败清零实例。 */
dpc_status_t dpc_psfb_init_f32(dpc_psfb_f32_t *psfb, const dpc_psfb_cfg_f32_t *cfg);

/** @brief 快环单拍执行软启动、移相双环、轻载 Burst 门控与故障保护。
 *  @note 变压器磁偏保护、ZVS 自适应死区、同步整流时序与硬件过流快断必须由 BSP/硬件独立保障。
 */
void dpc_psfb_fast_step_f32(dpc_psfb_f32_t *psfb, const dpc_psfb_in_f32_t *in, dpc_psfb_out_f32_t *out);

/** @brief 停机确认后清除故障锁存。 */
dpc_status_t dpc_psfb_clear_f32(dpc_psfb_f32_t *psfb);

#ifdef __cplusplus
}
#endif
#endif
