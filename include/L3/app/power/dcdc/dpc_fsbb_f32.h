/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_fsbb_f32.h
 *  @brief 四开关升降压变换器（FSBB）：Buck / Buck-Boost / Boost 三区平滑切换与双环控制。
 */
#ifndef DPC_FSBB_F32_H
#define DPC_FSBB_F32_H

#include "L2/ctrl/controller/dpc_pi_f32.h"
#include "L2/ctrl/ref/dpc_softstart_f32.h"
#include "L2/pe/protect/dpc_fault.h"

#ifdef __cplusplus
extern "C" {
#endif

/** FSBB 工作区标识。 */
#define DPC_FSBB_REGION_BUCK 0u
#define DPC_FSBB_REGION_BUCK_BOOST 1u
#define DPC_FSBB_REGION_BOOST 2u

/** FSBB 配置参数：外环电压 PI 输出电感电流参考，内环电流 PI 输出统一控制量 u ∈ [0, 2)。 */
typedef struct
{
    dpc_f32_t        ts;             /**< 快环周期 [s]，范围 [1e-6, 1e-3]。 */
    dpc_f32_t        slew;           /**< 输出电压软启动斜率 [V/s]，范围 (0, 1e6]。 */
    dpc_f32_t        v_in_min;       /**< 输入欠压限值 [V]，≥ 1e-3。 */
    dpc_f32_t        v_in_max;       /**< 输入过压限值 [V]，≤ 1e6 且 > v_in_min。 */
    dpc_f32_t        v_out_trip;     /**< 输出过压保护阈值 [V]，范围 (0, 1e6]。 */
    dpc_f32_t        current_trip;   /**< 电感电流幅值保护阈值 [A]，范围 (0, 1e6]。 */
    dpc_f32_t        duty_min;       /**< Buck 桥臂最小占空比 [-]，范围 [0, 0.2]。 */
    dpc_f32_t        duty_buck_max;  /**< Buck 桥臂最大占空比 [-]，范围 [0.8, 1.0]。 */
    dpc_f32_t        duty_boost_max; /**< Boost 桥臂最大占空比 [-]，范围 [0.1, 0.85]。 */
    dpc_f32_t        blend_band;     /**< Buck-Boost 过渡半宽 [-]，范围 [0.02, 0.25]。 */
    dpc_pi_cfg_f32_t outer;          /**< 电压外环 PI（[V]→[A]），输出限幅须含 0。 */
    dpc_pi_cfg_f32_t inner;          /**< 电流内环 PI（[A]→u），输出限幅须在 [0, 1+duty_boost_max]。 */
} dpc_fsbb_cfg_f32_t;

/** FSBB 同拍物理采样与命令。 */
typedef struct
{
    dpc_f32_t vin;                   /**< 输入电压 [V]。 */
    dpc_f32_t vout;                  /**< 输出电压 [V]。 */
    dpc_f32_t il;                    /**< 电感电流 [A]。 */
    dpc_f32_t reference;             /**< 输出电压参考 [V]，范围 [0, v_out_trip)。 */
    uint32_t  sample_valid;          /**< ADC 采样有效为 1。 */
    uint32_t  enable;                /**< 软件运行使能请求 0 或 1。 */
} dpc_fsbb_in_f32_t;

/** FSBB 单拍调制输出与状态。 */
typedef struct
{
    dpc_f32_t duty_buck;             /**< 输入侧 Buck 半桥占空比 [-]，[0, duty_buck_max]。 */
    dpc_f32_t duty_boost;            /**< 输出侧 Boost 半桥下管占空比 [-]，[0, duty_boost_max]。 */
    dpc_f32_t control_u;             /**< 统一控制变量 u [-]。 */
    dpc_f32_t ramp_ref;              /**< 当前软启动目标电压 [V]。 */
    dpc_f32_t current_ref;           /**< 当前电流内环参考 [A]。 */
    uint32_t  region;                /**< 当前工作区 DPC_FSBB_REGION_*。 */
    uint32_t  pwm_enable;            /**< 请求 BSP 使能 PWM（1）或封波（0）。 */
    uint32_t  faults;                /**< 锁存故障位掩码。 */
} dpc_fsbb_out_f32_t;

/** FSBB 实例状态（单写者，零动态分配）。 */
typedef struct
{
    dpc_pi_f32_t        outer;       /**< 电压外环 PI。 */
    dpc_pi_f32_t        inner;       /**< 电流内环 PI。 */
    dpc_softstart_f32_t start;       /**< 软启动斜坡状态。 */
    dpc_fault_t         fault;       /**< 故障锁存器。 */
    dpc_f32_t           v_in_min;    /**< 输入欠压门限 [V]。 */
    dpc_f32_t           v_in_max;    /**< 输入过压门限 [V]。 */
    dpc_f32_t           v_out_trip;  /**< 输出过压门限 [V]。 */
    dpc_f32_t           i_trip;      /**< 电感过流门限 [A]。 */
    dpc_f32_t           d_min;       /**< Buck 最小占空比。 */
    dpc_f32_t           d_buck_max;  /**< Buck 最大占空比。 */
    dpc_f32_t           d_boost_max; /**< Boost 最大占空比。 */
    dpc_f32_t           band;        /**< 过渡半宽。 */
    dpc_f32_t           inv_2band;   /**< 1 / (2 * band) 预计算倒数。 */
    uint32_t            ready;       /**< 初始化就绪标志。 */
    uint32_t            armed;       /**< 上一拍使能记录。 */
} dpc_fsbb_f32_t;

/** @brief 初始化 FSBB 控制器与保护边界；失败清零实例。
 *  @param[out] fsbb 独占实例。
 *  @param[in] cfg 拓扑与双环参数。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_fsbb_init_f32(dpc_fsbb_f32_t *fsbb, const dpc_fsbb_cfg_f32_t *cfg);

/** @brief 快环单拍执行软启动、双环控制、三区平滑占空比映射及软件保护。
 *  @param[in,out] fsbb 独占实例。
 *  @param[in] in 同拍采样与使能命令。
 *  @param[out] out 完整覆盖的占空比与故障输出；故障或停机强制清零。
 *  @note 硬件死区、自举电容充电与过流快断必须由 BSP/硬件独立保障。
 */
void dpc_fsbb_fast_step_f32(dpc_fsbb_f32_t *fsbb, const dpc_fsbb_in_f32_t *in, dpc_fsbb_out_f32_t *out);

/** @brief 停机确认后清除锁存故障。
 *  @param[in,out] fsbb 已初始化且处于停机态的实例。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_STATE。
 */
dpc_status_t dpc_fsbb_clear_f32(dpc_fsbb_f32_t *fsbb);

#ifdef __cplusplus
}
#endif
#endif
