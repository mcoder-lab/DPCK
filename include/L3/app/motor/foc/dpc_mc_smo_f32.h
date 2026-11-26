/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_mc_smo_f32.h
 *  @brief PMSM 预对齐、I/f 爬坡及滑模反电势锁相接管的无感 FOC。
 */
#ifndef DPC_MC_SMO_F32_H
#define DPC_MC_SMO_F32_H

#include "L3/app/motor/foc/dpc_foc_current_f32.h"
#include "L2/ctrl/observer/dpc_smo_f32.h"
#include "L2/pe/protect/dpc_fault.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DPC_MC_SMO_STOP 0u
#define DPC_MC_SMO_ALIGN 1u
#define DPC_MC_SMO_IF 2u
#define DPC_MC_SMO_CLOSED 3u

/** 无感 FOC 所有增益及状态机资格边界由调用方负责整定。 */
typedef struct
{
    dpc_foc_current_cfg_f32_t current;        /**< d/q FOC 控制器及 PMSM 参数。 */
    dpc_smo_cfg_f32_t         observer;       /**< 饱和滑模电流模型及 EMF-PLL。 */
    dpc_pi_cfg_f32_t          speed;          /**< 机械角速度 PI，输出 iq_ref [A]。 */
    dpc_f32_t                 current_trip;   /**< 相电流保护阈值 [A]。 */
    dpc_f32_t                 bus_min;        /**< 母线下限 [V]。 */
    dpc_f32_t                 bus_max;        /**< 母线上限 [V]。 */
    dpc_f32_t                 align_current;  /**< 对齐定子 d 轴电流 [A]，正。 */
    dpc_f32_t                 if_current;     /**< I/f 爬升期间 q 轴参考 [A]，正。 */
    dpc_f32_t                 if_accel;       /**< I/f 电角速度爬坡 [rad/s²]，正。 */
    dpc_f32_t                 if_omega_max;   /**< I/f 最大电角速度 [rad/s]。 */
    dpc_f32_t                 speed_limit;    /**< 机械角速度命令限幅 [rad/s]。 */
    dpc_f32_t                 transfer_angle; /**< 接管相位偏差绝对阈值 [rad]。 */
    dpc_f32_t                 transfer_speed; /**< 观测器与 I/f 速度偏差阈值 [rad/s]。 */
    uint32_t                  pole_pairs;     /**< 极对数 [1,128]。 */
    uint32_t                  align_ticks;    /**< 对齐持续快环拍数 [100,20000]。 */
    uint32_t                  transfer_ticks; /**< 接管持续合格拍数 [10,10000]。 */
    uint32_t                  if_timeout;     /**< I/f 最长快环拍数，超时故障。 */
} dpc_mc_smo_cfg_f32_t;

/** BSP 输入：上次已实际施加的电机 αβ 电压而非待输出 PWM。 */
typedef struct
{
    dpc_abc_f32_t currents;                   /**< 同拍三相电流 [A]。 */
    dpc_ab_f32_t  applied_vab;                /**< 已施加到电机的 αβ 电压 [V]。 */
    dpc_f32_t     bus;                        /**< 同拍直流母线 [V]。 */
    uint32_t      sample_valid;               /**< ADC 和施加电压估计有效 1。 */
    uint32_t      enable;                     /**< 运行请求 0 或 1。 */
} dpc_mc_smo_in_f32_t;

/** 输出始终完全覆盖。 */
typedef struct
{
    dpc_foc_current_out_f32_t control;        /**< 当前 PWM 与 dq 量。 */
    dpc_f32_t                 theta;          /**< 当前控制电角度 [rad]。 */
    dpc_f32_t                 iq_ref;         /**< 当前 q 轴命令 [A]。 */
    uint32_t                  state;          /**< STOP/ALIGN/IF/CLOSED。 */
    uint32_t                  pwm_enable;     /**< 仅请求使能；BSP 实施硬件保护。 */
    uint32_t                  faults;         /**< 锁存故障。 */
} dpc_mc_smo_out_f32_t;

/** 无感电流环、速度外环、I/f 状态机和滑模反电势观测器。 */
typedef struct
{
    dpc_foc_current_f32_t current;            /**< d/q FOC 内环。 */
    dpc_pi_f32_t          speed;              /**< 闭环速度 PI。 */
    dpc_smo_f32_t         observer;           /**< SMO 及反电势 PLL。 */
    dpc_fault_t           fault;              /**< 单写者故障锁存。 */
    dpc_f32_t             current_trip;       /**< 相电流保护阈值。 */
    dpc_f32_t             bus_min;            /**< 母线下限。 */
    dpc_f32_t             bus_max;            /**< 母线上限。 */
    dpc_f32_t             align_current;      /**< d 轴对齐电流。 */
    dpc_f32_t             if_current;         /**< I/f q 轴电流。 */
    dpc_f32_t             if_accel_step;      /**< I/f 每快拍速度增量 [rad/s]。 */
    dpc_f32_t             if_omega_max;       /**< I/f 最大电角速度。 */
    dpc_f32_t             speed_limit;        /**< 机械角速度上限。 */
    dpc_f32_t             transfer_angle;     /**< 接管误差范围 [rad]。 */
    dpc_f32_t             transfer_speed;     /**< 速度一致性范围 [rad/s]。 */
    dpc_f32_t             ts;                 /**< 快环 Ts [s]。 */
    dpc_f32_t             theta_if;           /**< I/f 运行角度 [rad]。 */
    dpc_f32_t             omega_if;           /**< I/f 电角速度 [rad/s]。 */
    dpc_f32_t             iq_ref;             /**< 速度环给出的 q 轴指令 [A]。 */
    uint32_t              pole_pairs;         /**< 极对数，用于电角速度到机械角速度换算。 */
    uint32_t              align_ticks;        /**< 对齐最少拍数。 */
    uint32_t              transfer_ticks;     /**< 连续接管资格拍数。 */
    uint32_t              if_timeout;         /**< I/f 超时。 */
    uint32_t              counter;            /**< 当前阶段经过拍数。 */
    uint32_t              transfer;           /**< 连续满足接管要求的拍数。 */
    uint32_t              state;              /**< 当前运行模式。 */
    uint32_t              bumpless_pending;   /**< IF 刚切入 CLOSED 标志，首拍慢环扣除比例项实现无扰切换。 */
    uint32_t              ready;              /**< 初始化成功。 */
    uint32_t              armed;              /**< 上一拍有运行请求。 */
} dpc_mc_smo_f32_t;

/** @brief 配置离散内环、SMO 和 I/f 启动状态机。
 *  @param[out] motor 失败时保持关闭的实例。
 *  @param[in] cfg 电机和启动参数及安全限幅。
 *  @return 状态码。
 */
dpc_status_t dpc_mc_smo_init_f32(dpc_mc_smo_f32_t *motor, const dpc_mc_smo_cfg_f32_t *cfg);

/** @brief 慢速闭环速度命令（仅 CLOSED 状态有效）。
 *  @param[in,out] motor 独占实例。
 *  @param[in] omega_m_ref 目标机械角速度 [rad/s]，只支持正向。
 *  @note 每个 speed.ts 调用一次，不得与快环并发写入。
 */
void dpc_mc_smo_slow_step_f32(dpc_mc_smo_f32_t *motor, dpc_f32_t omega_m_ref);

/** @brief 预对齐、I/f、相位接管和闭环 d/q FOC。
 *  @param[in,out] motor 独占实例。
 *  @param[in] in 经过 BSP 验证的同拍相电流及实际施加电压。
 *  @param[out] out 全部覆盖的 PWM 请求；任何故障立即清 PWM。
 */
void dpc_mc_smo_fast_step_f32(dpc_mc_smo_f32_t *motor, const dpc_mc_smo_in_f32_t *in, dpc_mc_smo_out_f32_t *out);

/** @brief 快环确认停机且外部检查恢复条件后才能清故障。
 *  @param[in,out] motor 独占实例。
 *  @return DPC_OK 或 DPC_ERR_STATE。
 */
dpc_status_t dpc_mc_smo_clear_f32(dpc_mc_smo_f32_t *motor);

#ifdef __cplusplus
}
#endif
#endif
