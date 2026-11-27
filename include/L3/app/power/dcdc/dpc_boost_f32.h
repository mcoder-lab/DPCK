/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_boost_f32.h
 *  @brief 同步升压 DC-DC 变换器（Boost）：电压/电感电流双环、解析占空比前馈、预偏置软启动与 RHPZ 限幅。
 */
#ifndef DPC_BOOST_F32_H
#define DPC_BOOST_F32_H

#include "L2/ctrl/controller/dpc_pi_f32.h"
#include "L2/ctrl/ref/dpc_softstart_f32.h"
#include "L2/pe/protect/dpc_fault.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 同步 Boost 配置参数。 */
typedef struct
{
    dpc_f32_t        ts;              /**< 快环周期 [s]，范围 [1e-6, 1e-2]。 */
    dpc_f32_t        slew;            /**< 输出电压软启动斜率 [V/s]，范围 (0, 1e6]。 */
    dpc_f32_t        v_in_min;        /**< 输入欠压门限 [V]，≥ 1e-3。 */
    dpc_f32_t        v_in_max;        /**< 输入过压门限 [V]，> v_in_min。 */
    dpc_f32_t        v_out_trip;      /**< 输出过压锁存门限 [V]，> v_in_min。 */
    dpc_f32_t        current_trip;    /**< 电感电流绝对过流门限 [A]，> 0。 */
    dpc_f32_t        duty_min;        /**< 下管最小占空比 [-]，范围 [0, 0.2]。 */
    dpc_f32_t        duty_max;        /**< 下管最大占空比 [-]，范围 (duty_min, 0.92]（防 RHPZ 失稳）。 */
    uint32_t         ff_enable;       /**< 开启稳态前馈 d_ff = 1 - Vin/Vout（0 关，1 开）。 */
    dpc_pi_cfg_f32_t outer;           /**< 电压外环 PI（[V]→[A]），ts 须等于快环周期。 */
    dpc_pi_cfg_f32_t inner;           /**< 电感电流内环 PI（[A]→[-] 占空比增量），ts 须等于快环周期。 */
} dpc_boost_cfg_f32_t;

/** 同步 Boost 同拍采样与使能输入。 */
typedef struct
{
    dpc_f32_t vin;                    /**< 输入电压 [V]。 */
    dpc_f32_t vout;                   /**< 输出电压 [V]。 */
    dpc_f32_t il;                     /**< 电感电流 [A]。 */
    dpc_f32_t reference;              /**< 输出电压设定 [V]（应 ≥ vin 且 < v_out_trip）。 */
    uint32_t  sample_valid;           /**< ADC 有效为 1。 */
    uint32_t  interlock_ok;           /**< 外部硬件联锁正常为 1。 */
    uint32_t  enable;                 /**< 软件使能 0 或 1。 */
} dpc_boost_in_f32_t;

/** 同步 Boost 快环输出。 */
typedef struct
{
    dpc_f32_t duty;                   /**< 升压下管（主开关）占空比 [-]，同步上管互补 1-duty，故障归 0。 */
    dpc_f32_t duty_ff;                /**< 解析占空比前馈分量 [-]。 */
    dpc_f32_t ramp_ref;               /**< 软启动限速后的电压参考 [V]。 */
    dpc_f32_t current_ref;            /**< 外环输出的电感电流参考 [A]。 */
    uint32_t  pwm_enable;             /**< 请求 BSP 使能 PWM（1）或立即封波（0）。 */
    uint32_t  faults;                 /**< 锁存故障位掩码。 */
} dpc_boost_out_f32_t;

/** 同步 Boost 运行实例（单写者，零动态分配）。 */
typedef struct
{
    dpc_pi_f32_t        outer;        /**< 电压外环 PI。 */
    dpc_pi_f32_t        inner;        /**< 电流内环 PI。 */
    dpc_softstart_f32_t start;        /**< 电压软启动斜坡。 */
    dpc_fault_t         fault;        /**< 故障锁存。 */
    dpc_f32_t           v_in_min;     /**< 输入欠压门限 [V]。 */
    dpc_f32_t           v_in_max;     /**< 输入过压门限 [V]。 */
    dpc_f32_t           v_out_trip;   /**< 输出过压锁存 [V]。 */
    dpc_f32_t           current_trip; /**< 电感过流门限 [A]。 */
    dpc_f32_t           duty_min;     /**< 占空比下限 [-]。 */
    dpc_f32_t           duty_max;     /**< 占空比上限 [-]。 */
    uint32_t            ff_enable;    /**< 前馈使能标志。 */
    uint32_t            ss_init;      /**< 预偏置软启动初始化标记。 */
    uint32_t            ready;        /**< 初始化完成。 */
    uint32_t            armed;        /**< 已观测运行请求。 */
} dpc_boost_f32_t;

/** @brief 初始化同步 Boost 电压/电流双环与保护门限，失败清零实例。 */
dpc_status_t dpc_boost_init_f32(dpc_boost_f32_t *boost, const dpc_boost_cfg_f32_t *cfg);

/** @brief 同步 Boost 快环单拍执行（预偏置软启 + 双环 + 解析前馈 + 方向抗饱和）。 */
void dpc_boost_fast_step_f32(dpc_boost_f32_t *boost, const dpc_boost_in_f32_t *in, dpc_boost_out_f32_t *out);

/** @brief 停机确认（enable=0）后清除 Boost 故障锁存。 */
dpc_status_t dpc_boost_clear_f32(dpc_boost_f32_t *boost);

#ifdef __cplusplus
}
#endif
#endif
