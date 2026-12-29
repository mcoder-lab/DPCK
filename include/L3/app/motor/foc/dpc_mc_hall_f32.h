/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_mc_hall_f32.h
 *  @brief 使用三路霍尔角度的 PMSM FOC 电流与速度双环。
 */
#ifndef DPC_MC_HALL_F32_H
#define DPC_MC_HALL_F32_H

#include "L3/app/motor/sensor/dpc_hall_f32.h"
#include "L3/app/motor/foc/dpc_foc_current_f32.h"
#include "L2/pe/protect/dpc_fault.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 霍尔 FOC 参数。 */
typedef struct
{
    dpc_foc_current_cfg_f32_t current;      /**< 有限、有效的电流 d/q 控制器参数。 */
    dpc_pi_cfg_f32_t          speed;        /**< 机械角速度误差 PI，输出 iq_ref [A]。 */
    dpc_hall_cfg_f32_t        hall;         /**< 3 位霍尔扇区与预测配置。 */
    dpc_f32_t                 speed_limit;  /**< 最大机械角速度 [rad/s]。 */
    dpc_f32_t                 current_trip; /**< 相电流过流阈值 [A]。 */
    dpc_f32_t                 bus_min;      /**< 母线欠压 [V]。 */
    dpc_f32_t                 bus_max;      /**< 母线过压 [V]。 */
} dpc_mc_hall_cfg_f32_t;

/** 同拍快速输入。 */
typedef struct
{
    dpc_abc_f32_t currents;                 /**< 三相物理电流 [A]。 */
    dpc_f32_t     bus;                      /**< 同拍母线 [V]。 */
    uint32_t      hall_code;                /**< 3 位 Hall 码，只允许 1..6 有效排列。 */
    uint32_t      sample_valid;             /**< ADC/Hall 有效 1。 */
    uint32_t      enable;                   /**< 请求 PWM 运行仅 0/1。 */
} dpc_mc_hall_in_f32_t;

/** 输出完全覆盖，由 BSP 实施 PWM 与硬件快速关断。 */
typedef struct
{
    dpc_foc_current_out_f32_t control;      /**< FOC 当前输出。 */
    uint32_t                  pwm_enable;   /**< PWM 请求。 */
    uint32_t                  faults;       /**< 锁存的软件故障。 */
} dpc_mc_hall_out_f32_t;

/** 霍尔角速度与电流环运行状态。 */
typedef struct
{
    dpc_foc_current_f32_t current;          /**< FOC 电流双 PI。 */
    dpc_pi_f32_t          speed;            /**< 速度慢环 PI。 */
    dpc_hall_f32_t        hall;             /**< Hall 边沿与插值器。 */
    dpc_fault_t           fault;            /**< 故障锁存。 */
    dpc_f32_t             speed_limit;      /**< 最大机械转速。 */
    dpc_f32_t             current_trip;     /**< 相电流保护阈值。 */
    dpc_f32_t             bus_min;          /**< 母线下界。 */
    dpc_f32_t             bus_max;          /**< 母线上界。 */
    dpc_f32_t             speed_filt;       /**< 速度慢环一阶低通滤波后的机械角速度 [rad/s]。 */
    dpc_f32_t             iq_ref;           /**< 慢环给快环的扭矩电流参考。 */
    uint32_t              ready;            /**< 初始化成功。 */
    uint32_t              armed;            /**< 上一拍有效运行请求。 */
} dpc_mc_hall_f32_t;

/** @brief 初始化 Hall FOC，错误时将实例保持关闭。
 *  @param[out] motor 实例。
 *  @param[in] cfg 电机及安全界限。
 *  @return 状态码。
 */
dpc_status_t dpc_mc_hall_init_f32(dpc_mc_hall_f32_t *motor, const dpc_mc_hall_cfg_f32_t *cfg);

/** @brief 按速度环独立慢周期更新 iq_ref。
 *  @param[in,out] motor 独占实例。
 *  @param[in] omega_m_ref 机械角速度命令 [rad/s]，有限。
 *  @note 与快环串行调度，BSP 必须保证周期为 speed.ts。
 */
void dpc_mc_hall_slow_step_f32(dpc_mc_hall_f32_t *motor, dpc_f32_t omega_m_ref);

/** @brief 快速环：传感器边沿、电流校验及 d/q FOC。
 *  @param[in,out] motor 独占实例。
 *  @param[in] in 同拍采样与 Hall 码。
 *  @param[out] out 所有字段完全覆盖的 PWM 请求。
 */
void dpc_mc_hall_fast_step_f32(dpc_mc_hall_f32_t *motor, const dpc_mc_hall_in_f32_t *in, dpc_mc_hall_out_f32_t *out);

/** @brief 停机确认后清除故障锁存。
 *  @param[in,out] motor 独占实例。
 *  @return DPC_OK 或 DPC_ERR_STATE。
 */
dpc_status_t dpc_mc_hall_clear_f32(dpc_mc_hall_f32_t *motor);

#ifdef __cplusplus
}
#endif
#endif
