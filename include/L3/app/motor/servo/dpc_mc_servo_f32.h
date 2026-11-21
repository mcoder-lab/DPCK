/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_mc_servo_f32.h
 *  @brief 工业三环位置伺服：S 曲线规划、位置/速度/电流三环、速度/加速度前馈与双机械谐振陷波。
 */
#ifndef DPC_MC_SERVO_F32_H
#define DPC_MC_SERVO_F32_H

#include "L1/math/dpc_angle_f32.h"
#include "L2/ctrl/controller/dpc_notch_f32.h"
#include "L2/ctrl/controller/dpc_pi_f32.h"
#include "L2/ctrl/ref/dpc_scurve_f32.h"
#include "L2/pe/protect/dpc_fault.h"
#include "L3/app/motor/foc/dpc_foc_current_f32.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 工业伺服控制模式。 */
#define DPC_SERVO_MODE_POSITION 0u
#define DPC_SERVO_MODE_VELOCITY 1u
#define DPC_SERVO_MODE_TORQUE 2u

/** 工业三环位置伺服配置参数。 */
typedef struct
{
    dpc_foc_current_cfg_f32_t current;       /**< 内环 d/q FOC 电流控制器（含 SVPWM 与死区补偿）。 */
    dpc_scurve_cfg_f32_t      traj;          /**< S 曲线位置轨迹规划器（周期 ts 须等于快环周期）。 */
    dpc_pi_cfg_f32_t          vel_pi;        /**< 速度环 PI（[rad/s]→[A]），ts 须等于快环周期。 */
    dpc_notch_cfg_f32_t       notch1;        /**< 第一级机械谐振陷波器配置（使能时有效）。 */
    dpc_notch_cfg_f32_t       notch2;        /**< 第二级机械谐振陷波器配置（使能时有效）。 */
    uint32_t                  notch1_enable; /**< 第一级陷波器使能（0 关闭，1 使能）。 */
    uint32_t                  notch2_enable; /**< 第二级陷波器使能（0 关闭，1 使能）。 */
    uint32_t                  pole_pairs;    /**< 电机极对数 [1, 128]。 */
    dpc_f32_t                 ts;            /**< 快环周期 [s]，范围 [1e-6, 1e-3]。 */
    dpc_f32_t                 kp_pos;        /**< 位置环比例增益 [1/s]，范围 (0, 1e4]。 */
    dpc_f32_t                 kff_vel;       /**< 速度前馈系数 [-]，范围 [0, 1.5]。 */
    dpc_f32_t                 kff_acc;       /**< 加速度/惯量前馈系数 [A/(rad/s²)]，≥ 0。 */
    dpc_f32_t                 vel_limit;     /**< 速度环参考限幅 [rad/s]，> 0。 */
    dpc_f32_t                 vel_trip;      /**< 飞车超速保护门限 [rad/s]，> vel_limit。 */
    dpc_f32_t                 pos_err_trip;  /**< 位置跟随误差超限保护门限 [rad]，> 0。 */
    dpc_f32_t                 i_limit;       /**< 伺服 q 轴转矩电流限幅 [A]，> 0。 */
    dpc_f32_t                 i_trip;        /**< 相电流过流跳闸门限 [A]，> i_limit。 */
    dpc_f32_t                 bus_min;       /**< 直流母线欠压门限 [V]，> 0。 */
    dpc_f32_t                 bus_max;       /**< 直流母线过压门限 [V]，> bus_min。 */
} dpc_mc_servo_cfg_f32_t;

/** 工业三环伺服快环单拍输入。 */
typedef struct
{
    dpc_abc_f32_t currents;                  /**< 同拍三相相电流 [A]。 */
    dpc_f32_t     pos_fb;                    /**< 多圈连续机械位置反馈 [rad]。 */
    dpc_f32_t     vel_fb;                    /**< 机械角速度反馈 [rad/s]。 */
    dpc_f32_t     theta_e;                   /**< 电角度反馈 [rad]。 */
    dpc_f32_t     vdc;                       /**< 直流母线电压 [V]。 */
    dpc_f32_t     pos_cmd;                   /**< 位置模式目标机械位置 [rad]。 */
    dpc_f32_t     vel_cmd;                   /**< 速度模式目标机械角速度 [rad/s]。 */
    dpc_f32_t     iq_cmd;                    /**< 转矩模式目标 q 轴电流 [A]。 */
    uint32_t      mode;                      /**< DPC_SERVO_MODE_POSITION / VELOCITY / TORQUE。 */
    uint32_t      sample_valid;              /**< 编码器与 ADC 采样有效为 1。 */
    uint32_t      interlock_ok;              /**< STO 安全转矩关断与限位互锁正常为 1。 */
    uint32_t      enable;                    /**< 伺服使能请求 0 或 1。 */
} dpc_mc_servo_in_f32_t;

/** 工业三环伺服输出。 */
typedef struct
{
    dpc_foc_current_out_f32_t control;       /**< 内环三相 SVPWM 占空比与 dq 电流/电压。 */
    dpc_f32_t                 pos_ref;       /**< S 曲线规划当前位置参考 [rad]。 */
    dpc_f32_t                 pos_err;       /**< 位置跟随误差 pos_ref - pos_fb [rad]。 */
    dpc_f32_t                 vel_ref;       /**< 速度环有效参考 [rad/s]。 */
    dpc_f32_t                 iq_ref;        /**< 陷波与限幅后的最终 q 轴转矩电流参考 [A]。 */
    uint32_t                  in_position;   /**< 位置模式下稳态到位标志（|pos_err| 极小且指令到位）。 */
    uint32_t                  pwm_enable;    /**< 请求 BSP 使能 PWM（1）或封波（0）。 */
    uint32_t                  faults;        /**< 锁存故障位掩码。 */
} dpc_mc_servo_out_f32_t;

/** 工业三环伺服运行实例（单写者，零动态分配）。 */
typedef struct
{
    dpc_foc_current_f32_t current;           /**< d/q 电流内环。 */
    dpc_scurve_f32_t      traj;              /**< S 曲线位置轨迹规划器。 */
    dpc_pi_f32_t          vel_pi;            /**< 速度环 PI。 */
    dpc_notch_f32_t       notch1;            /**< 机械谐振陷波器 1。 */
    dpc_notch_f32_t       notch2;            /**< 机械谐振陷波器 2。 */
    dpc_fault_t           fault;             /**< 故障锁存。 */
    dpc_f32_t             kp_pos;            /**< 位置比例增益 [1/s]。 */
    dpc_f32_t             kff_vel;           /**< 速度前馈系数 [-]。 */
    dpc_f32_t             kff_acc;           /**< 加速度前馈系数 [A/(rad/s²)]。 */
    dpc_f32_t             vel_limit;         /**< 速度限幅 [rad/s]。 */
    dpc_f32_t             vel_trip;          /**< 超速跳闸 [rad/s]。 */
    dpc_f32_t             pos_err_trip;      /**< 跟随误差跳闸 [rad]。 */
    dpc_f32_t             i_limit;           /**< q 轴限流 [A]。 */
    dpc_f32_t             i_trip;            /**< 过流跳闸 [A]。 */
    dpc_f32_t             bus_min;           /**< 欠压跳闸 [V]。 */
    dpc_f32_t             bus_max;           /**< 过压跳闸 [V]。 */
    dpc_f32_t             last_iq_ref;       /**< 上拍有效 q 轴电流（模式无扰切换用）。 */
    uint32_t              notch1_en;         /**< 陷波器 1 使能。 */
    uint32_t              notch2_en;         /**< 陷波器 2 使能。 */
    uint32_t              pole_pairs;        /**< 极对数。 */
    uint32_t              last_mode;         /**< 上拍控制模式。 */
    uint32_t              ready;             /**< 初始化就绪。 */
    uint32_t              armed;             /**< 上拍使能状态。 */
} dpc_mc_servo_f32_t;

/** @brief 初始化工业三环伺服控制器；失败清零实例。 */
dpc_status_t dpc_mc_servo_init_f32(dpc_mc_servo_f32_t *servo, const dpc_mc_servo_cfg_f32_t *cfg);

/** @brief 快环单拍执行 S 曲线轨迹、三环串级控制、前馈、机械陷波及安全保护。
 *  @note STO 硬件安全转矩关断、机械硬限位开关与抱闸时序必须由外部硬件安全回路独立保证。
 */
void dpc_mc_servo_fast_step_f32(dpc_mc_servo_f32_t *servo, const dpc_mc_servo_in_f32_t *in,
                                dpc_mc_servo_out_f32_t *out);

/** @brief 确认停机（enable=0）后清除故障锁存。 */
dpc_status_t dpc_mc_servo_clear_f32(dpc_mc_servo_f32_t *servo);

#ifdef __cplusplus
}
#endif
#endif
