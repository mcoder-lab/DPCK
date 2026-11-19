/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_mc_foc_f32.h
 *  @brief 带增量编码器测速及独立快速环入口的 PMSM FOC。
 */
#ifndef DPC_MC_FOC_F32_H
#define DPC_MC_FOC_F32_H

#include "L3/app/motor/foc/dpc_foc_current_f32.h"
#include "L3/app/motor/sensor/dpc_enc_inc_f32.h"
#include "L1/dsp/dpc_lpf1_f32.h"
#include "L2/pe/protect/dpc_fault.h"

#ifdef __cplusplus
extern "C"
{
#endif

    /** PMSM 有感 FOC 参数。由 BSP 在停机时提供。 */
    typedef struct
    {
        dpc_foc_current_cfg_f32_t current; /**< d/q 内环参数。 */
        dpc_pi_cfg_f32_t speed; /**< 速度 PI，输入 [rad/s]，输出 [A]。限幅须跨零。 */
        dpc_enc_inc_cfg_f32_t encoder;   /**< 增量编码器方向、计数和对准零点。 */
        dpc_f32_t             speed_tau; /**< 测速滤波时间常数 [s]，范围 [1e-6, 1]。 */
        dpc_f32_t speed_limit;  /**< 命令与测速幅值上限 [rad/s]，范围 (0, 1e5]。 */
        dpc_f32_t current_trip; /**< 相电流幅值保护阈值 [A]，范围 (0, 1e6]。 */
        dpc_f32_t bus_min;      /**< 母线下限 [V]，范围 [1e-3, bus_max)。 */
        dpc_f32_t bus_max;      /**< 母线上限 [V]，范围 (bus_min, 1e6]。 */
    } dpc_mc_foc_cfg_f32_t;

    /** 快速环输入。 */
    typedef struct
    {
        dpc_abc_f32_t currents;      /**< A/B/C 相电流 [A]。 */
        dpc_f32_t     bus;           /**< 同拍母线电压 [V]。 */
        uint32_t      encoder_count; /**< 归一化增量计数，范围 [0, 每圈计数)。 */
        uint32_t      sample_valid;  /**< ADC/编码器有效为 1。 */
        uint32_t      enable;        /**< 请求运行，允许值 0 或 1。 */
    } dpc_mc_foc_in_f32_t;

    /** 保持到下一拍的快速环命令。 */
    typedef struct
    {
        dpc_foc_current_out_f32_t control; /**< 物理量与归一化调制输出。停机时清零。 */
        uint32_t                  pwm_enable; /**< 请求 BSP 使能 1 或关闭 0。 */
        uint32_t                  faults;     /**< 锁存故障位。 */
    } dpc_mc_foc_out_f32_t;

    /** 应用实例。两个调度入口由同一个所有者串行调用。 */
    typedef struct
    {
        dpc_foc_current_f32_t current;      /**< 电流环。 */
        dpc_pi_f32_t          speed;        /**< 速度 PI。 */
        dpc_enc_inc_f32_t     encoder;      /**< 角度配置和慢速测速。 */
        dpc_lpf1_f32_t        filter;       /**< 机械测速滤波。 */
        dpc_fault_t           fault;        /**< 应用锁存故障。 */
        dpc_f32_t             speed_limit;  /**< 允许转速幅值 [rad/s]。 */
        dpc_f32_t             current_trip; /**< 相电流阈值 [A]。 */
        dpc_f32_t             bus_min;      /**< 母线下限 [V]。 */
        dpc_f32_t             bus_max;      /**< 母线上限 [V]。 */
        dpc_f32_t             iq_ref;       /**< 最近速度环给出的 q 轴参考 [A]。 */
        uint32_t              ready;        /**< 初始化成功为 1。 */
        uint32_t              armed; /**< 上次快环观测到的使能命令，0 或 1。 */
    } dpc_mc_foc_f32_t;

    /** @brief 初始化 FOC 与编码器。
 *  @param[out] motor 实例。失败时状态保持关闭。
 *  @param[in] cfg 参数与运行约束。
 *  @return 状态码。
 *  @note 仅初始化，BSP 提供已对准的编码器零位。
 */
    dpc_status_t dpc_mc_foc_init_f32(dpc_mc_foc_f32_t *motor, const dpc_mc_foc_cfg_f32_t *cfg);

    /** @brief 按速度 PI 配置的周期更新 iq 参考与估计速度。
 *  @param[in,out] motor 独占实例。
 *  @param[in] count 有效编码器计数 [0, 每圈计数)。
 *  @param[in] speed_ref 机械转速命令 [rad/s]，限幅到 speed_limit。
 *  @param[in] enable 请求运行 0 或 1。
 *  @note 慢速环。相邻计数的真实变化须少于机械半圈。
 */
    void dpc_mc_foc_slow_step_f32(dpc_mc_foc_f32_t *motor, uint32_t count, dpc_f32_t speed_ref,
                                  uint32_t enable);

    /** @brief 验证同拍采样并更新三相 PWM 请求。
 *  @param[in,out] motor 独占实例。
 *  @param[in] in ADC、编码器及使能快照。
 *  @param[out] out 每拍完整覆盖的输出。
 *  @note 快速环。由 BSP 执行 PWM 和独立硬件保护。
 */
    void dpc_mc_foc_fast_step_f32(dpc_mc_foc_f32_t *motor, const dpc_mc_foc_in_f32_t *in,
                                  dpc_mc_foc_out_f32_t *out);

    /** @brief 停机后确认故障并清除锁存。
 *  @param[in,out] motor 已初始化且快环观察到停止命令的实例。
 *  @return 状态码。运行请求仍为 1 时返回 DPC_ERR_STATE。
 *  @note 后台，由同一所有者串行调用。
 */
    dpc_status_t dpc_mc_foc_clear_f32(dpc_mc_foc_f32_t *motor);

#ifdef __cplusplus
}
#endif
#endif
