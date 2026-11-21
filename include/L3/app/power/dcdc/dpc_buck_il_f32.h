/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_buck_il_f32.h
 *  @brief 多相交错并联 Buck（2–4 相）：公共电压外环、每相独立均流内环与轻载动态切相/加相。
 */
#ifndef DPC_BUCK_IL_F32_H
#define DPC_BUCK_IL_F32_H

#include "L2/ctrl/controller/dpc_pi_f32.h"
#include "L2/ctrl/ref/dpc_softstart_f32.h"
#include "L2/pe/modulation/dpc_interleave_f32.h"
#include "L2/pe/protect/dpc_fault.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 支持的最大交错并联相数。 */
#define DPC_BUCK_IL_MAX_PHASES 4u

/** 多相交错 Buck 配置参数。 */
typedef struct
{
    uint32_t         phase_count;                       /**< 硬件总相数，范围 [2, 4]。 */
    uint32_t         min_phases;                        /**< 允许切相保留的最少活动相数，范围 [1, phase_count]。 */
    uint32_t         shed_dwell_ticks;                  /**< 切相/加相防抖最小驻留拍数，范围 [1, 1000000]。 */
    dpc_f32_t        ts;                                /**< 快环采样周期 [s]，范围 [1e-6, 1e-3]。 */
    dpc_f32_t        slew;                              /**< 输出电压软启动斜率 [V/s]，范围 (0, 1e6]。 */
    dpc_f32_t        v_in_min;                          /**< 输入欠压门限 [V]，≥ 1e-3。 */
    dpc_f32_t        v_in_max;                          /**< 输入过压门限 [V]，> v_in_min 且 ≤ 1e6。 */
    dpc_f32_t        v_out_trip;                        /**< 输出过压保护门限 [V]，范围 (0, 1e6]。 */
    dpc_f32_t        phase_current_trip;                /**< 单相过流保护门限 [A]，范围 (0, 1e6]。 */
    dpc_f32_t        shed_down_per_phase;               /**< 减相电流阈值 [A/相]，≥ 0。 */
    dpc_f32_t        shed_up_per_phase;                 /**< 加相电流阈值 [A/相]，> shed_down。 */
    dpc_pi_cfg_f32_t outer;                             /**< 公共电压外环 PI（[V]→总电流 [A]），限幅含 0。 */
    dpc_pi_cfg_f32_t inner;                             /**< 单相均流内环 PI（[A]→占空比 [0, 1]），每相独立实例。 */
} dpc_buck_il_cfg_f32_t;

/** 同拍物理测量与运行指令。 */
typedef struct
{
    dpc_f32_t vin;                                      /**< 输入电压 [V]。 */
    dpc_f32_t vout;                                     /**< 输出电压 [V]。 */
    dpc_f32_t i_phase[DPC_BUCK_IL_MAX_PHASES];          /**< 各相电感电流 [A]（仅 0..phase_count-1 有效）。 */
    dpc_f32_t reference;                                /**< 输出电压命令 [V]，范围 [0, v_out_trip)。 */
    uint32_t  sample_valid;                             /**< ADC 采样有效为 1。 */
    uint32_t  enable;                                   /**< 软件使能请求 0 或 1。 */
} dpc_buck_il_in_f32_t;

/** 多相占空比、交错载波相位与切相输出。 */
typedef struct
{
    dpc_f32_t duty[DPC_BUCK_IL_MAX_PHASES];             /**< 各相归一化占空比 [-]，非活动相为 0。 */
    dpc_f32_t phase_offset[DPC_BUCK_IL_MAX_PHASES];     /**< 各相交错周期相位偏移 [0, 1)。 */
    uint32_t  phase_enable[DPC_BUCK_IL_MAX_PHASES];     /**< 各相独立 PWM 使能许可 0 或 1。 */
    dpc_f32_t ramp_ref;                                 /**< 当前软启动目标电压 [V]。 */
    dpc_f32_t total_current_ref;                        /**< 电压外环输出的总电流参考 [A]。 */
    dpc_f32_t phase_current_ref;                        /**< 均分给每活动相的电流参考 [A]。 */
    uint32_t  active_phases;                            /**< 当前活动相数 [0, phase_count]。 */
    uint32_t  pwm_enable;                               /**< 总 PWM 使能请求 0 或 1。 */
    uint32_t  faults;                                   /**< 锁存故障位掩码。 */
} dpc_buck_il_out_f32_t;

/** 多相交错 Buck 运行实例（单写者，零动态分配）。 */
typedef struct
{
    dpc_pi_f32_t         outer;                         /**< 公共电压外环 PI。 */
    dpc_pi_f32_t         inner[DPC_BUCK_IL_MAX_PHASES]; /**< 每相独立电流环 PI。 */
    dpc_softstart_f32_t  start;                         /**< 电压软启动。 */
    dpc_interleave_f32_t interleave;                    /**< L2 均匀交错相位分配器。 */
    dpc_fault_t          fault;                         /**< 故障锁存。 */
    dpc_f32_t            v_in_min;                      /**< 输入欠压门限 [V]。 */
    dpc_f32_t            v_in_max;                      /**< 输入过压门限 [V]。 */
    dpc_f32_t            v_out_trip;                    /**< 输出过压门限 [V]。 */
    dpc_f32_t            i_trip;                        /**< 单相过流门限 [A]。 */
    dpc_f32_t            shed_down;                     /**< 减相电流阈值 [A/相]。 */
    dpc_f32_t            shed_up;                       /**< 加相电流阈值 [A/相]。 */
    uint32_t             phase_count;                   /**< 硬件总相数。 */
    uint32_t             min_phases;                    /**< 最少活动相数。 */
    uint32_t             active_phases;                 /**< 当前活动相数。 */
    uint32_t             shed_dwell;                    /**< 切相最小驻留拍数。 */
    uint32_t             dwell_cnt;                     /**< 当前驻留计数。 */
    uint32_t             ready;                         /**< 初始化就绪。 */
    uint32_t             armed;                         /**< 上拍使能状态。 */
} dpc_buck_il_f32_t;

/** @brief 初始化多相交错 Buck 与各相均流环；失败清零。 */
dpc_status_t dpc_buck_il_init_f32(dpc_buck_il_f32_t *il_buck, const dpc_buck_il_cfg_f32_t *cfg);

/** @brief 快环单拍执行软启动、电压外环、动态切相与每相独立均流控制。
 *  @note 多通道 PWM 相位同步重装与硬件过流封波由 BSP 保证。
 */
void dpc_buck_il_fast_step_f32(dpc_buck_il_f32_t *il_buck, const dpc_buck_il_in_f32_t *in,
                               dpc_buck_il_out_f32_t *out);

/** @brief 停机确认后清除故障锁存。 */
dpc_status_t dpc_buck_il_clear_f32(dpc_buck_il_f32_t *il_buck);

#ifdef __cplusplus
}
#endif
#endif
