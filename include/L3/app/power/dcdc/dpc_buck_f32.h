/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_buck_f32.h
 *  @brief Buck 电压模式与平均电流模式，输出归一化 PWM 请求。
 */
#ifndef DPC_BUCK_F32_H
#define DPC_BUCK_F32_H

#include "L2/ctrl/controller/dpc_2p2z_f32.h"
#include "L2/ctrl/controller/dpc_pi_f32.h"
#include "L2/ctrl/ref/dpc_softstart_f32.h"
#include "L2/pe/protect/dpc_fault.h"

#ifdef __cplusplus
extern "C"
{
#endif

#define DPC_BUCK_VOLTAGE_MODE 0u
#define DPC_BUCK_CURRENT_MODE 1u

    /** Buck 配置。电压模式使用 2P2Z；平均电流模式使用双 PI。 */
    typedef struct
    {
        uint32_t  mode;             /**< DPC_BUCK_VOLTAGE_MODE 或 DPC_BUCK_CURRENT_MODE。 */
        dpc_f32_t ts;               /**< 快环周期 [s]，范围 [1e-6, 1]。 */
        dpc_f32_t slew;             /**< 输出电压软启动斜率 [V/s]，范围 (0, 1e6]。 */
        dpc_f32_t v_in_min;         /**< 输入欠压限值 [V]，≥ 1e-3。 */
        dpc_f32_t v_in_max;         /**< 输入过压限值 [V]，≤ 1e6 且大于 v_in_min。 */
        dpc_f32_t v_out_trip;       /**< 输出过压阈值 [V]，范围 (0, 1e6]。 */
        dpc_f32_t current_trip;     /**< 电感电流幅值保护阈值 [A]，范围 (0, 1e6]。 */
        dpc_2p2z_cfg_f32_t voltage; /**< 电压模式 [V] 到占空比 [-]，输出范围含零。 */
        dpc_pi_cfg_f32_t outer; /**< 电压外环 [V] 到电流参考 [A]，输出范围含零。 */
        dpc_pi_cfg_f32_t inner; /**< 电流内环 [A] 到占空比 [-]，输出范围含零。 */
    } dpc_buck_cfg_f32_t;

    /** Buck 的物理采样和命令。 */
    typedef struct
    {
        dpc_f32_t vin;          /**< 输入电压 [V]。 */
        dpc_f32_t vout;         /**< 输出电压 [V]。 */
        dpc_f32_t il;           /**< 电感电流 [A]。 */
        dpc_f32_t reference;    /**< 输出电压命令 [V]，范围 [0, v_out_trip)。 */
        uint32_t  sample_valid; /**< ADC 有效为 1。 */
        uint32_t  enable;       /**< PWM 运行请求 0 或 1。 */
    } dpc_buck_in_f32_t;

    /** 一拍输出，停机或故障时占空比清零。 */
    typedef struct
    {
        dpc_f32_t duty;        /**< 归一化占空比 [-]，范围 [0, 1]。 */
        dpc_f32_t ramp_ref;    /**< 软启动电压 [V]。 */
        dpc_f32_t current_ref; /**< 平均电流模式的电流参考 [A]。 */
        uint32_t  pwm_enable;  /**< 请求 BSP 使能 1 或关断 0。 */
        uint32_t  faults;      /**< 锁存故障位。 */
    } dpc_buck_out_f32_t;

    /** Buck 控制和保护状态。所有接口由同一个上下文串行执行。 */
    typedef struct
    {
        dpc_2p2z_f32_t      voltage;      /**< 电压模式离散补偿器。 */
        dpc_pi_f32_t        outer;        /**< 平均电流模式电压 PI。 */
        dpc_pi_f32_t        inner;        /**< 平均电流模式电流 PI。 */
        dpc_softstart_f32_t start;        /**< 软启动状态。 */
        dpc_fault_t         fault;        /**< 故障锁存。 */
        dpc_f32_t           v_in_min;     /**< 输入电压下限 [V]。 */
        dpc_f32_t           v_in_max;     /**< 输入电压上限 [V]。 */
        dpc_f32_t           v_out_trip;   /**< 输出过压阈值 [V]。 */
        dpc_f32_t           current_trip; /**< 电感电流保护幅值 [A]。 */
        uint32_t            mode;         /**< 工作模式。 */
        uint32_t            ready;        /**< 初始化成功为 1。 */
        uint32_t            armed;        /**< 最近一次有效 PWM 运行请求。 */
    } dpc_buck_f32_t;

    /** @brief 初始化所选拓扑控制模式。
 *  @param[out] buck 实例。失败时状态保持关闭。
 *  @param[in] cfg 拓扑、控制器和保护配置。
 *  @return 状态码。
 *  @note 仅初始化。
 */
    dpc_status_t dpc_buck_init_f32(dpc_buck_f32_t *buck, const dpc_buck_cfg_f32_t *cfg);

    /** @brief 执行软启动、控制律和故障处理。
 *  @param[in,out] buck 独占实例。
 *  @param[in] in 同拍采样与命令。
 *  @param[out] out 每拍完整覆盖的结果。
 *  @note 快速环。双 PI 在快环同拍更新，外环带宽按慢于内环整定。
 */
    void dpc_buck_fast_step_f32(dpc_buck_f32_t *buck, const dpc_buck_in_f32_t *in,
                                dpc_buck_out_f32_t *out);

    /** @brief 停机且应用确认恢复条件后清除故障。
 *  @param[in,out] buck 已初始化实例。
 *  @return 状态码。运行中无法清除。
 *  @note 后台，由同一所有者串行调用。
 */
    dpc_status_t dpc_buck_clear_f32(dpc_buck_f32_t *buck);

#ifdef __cplusplus
}
#endif
#endif
