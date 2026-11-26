/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_mc_bldc_f32.h
 *  @brief 无刷直流电机（BLDC）六步方波驱动：霍尔有感换相、反电势过零（ZCD）无感 30° 换相与双环调速。
 */
#ifndef DPC_MC_BLDC_F32_H
#define DPC_MC_BLDC_F32_H

#include "L1/dsp/dpc_transform_f32.h"
#include "L2/ctrl/controller/dpc_pi_f32.h"
#include "L2/ctrl/ref/dpc_ramp_f32.h"
#include "L2/pe/protect/dpc_fault.h"

#ifdef __cplusplus
extern "C" {
#endif

/** BLDC 换相模式：0 霍尔有感，1 反电势过零无感。 */
#define DPC_BLDC_MODE_HALL 0u
#define DPC_BLDC_MODE_SENSORLESS 1u

/** BLDC 运行状态机阶段。 */
#define DPC_BLDC_STATE_STOP 0u
#define DPC_BLDC_STATE_ALIGN 1u
#define DPC_BLDC_STATE_RAMP 2u
#define DPC_BLDC_STATE_CLOSED 3u

/** 六管桥臂门控位掩码（高/低侧）。 */
#define DPC_BLDC_GATE_AH UINT32_C(0x01)
#define DPC_BLDC_GATE_AL UINT32_C(0x02)
#define DPC_BLDC_GATE_BH UINT32_C(0x04)
#define DPC_BLDC_GATE_BL UINT32_C(0x08)
#define DPC_BLDC_GATE_CH UINT32_C(0x10)
#define DPC_BLDC_GATE_CL UINT32_C(0x20)

/** BLDC 六步方波驱动配置参数。 */
typedef struct
{
    dpc_pi_cfg_f32_t speed_pi;          /**< 机械角速度外环 PI（[rad/s]→[A]），ts 须等于快环周期。 */
    dpc_pi_cfg_f32_t current_pi;        /**< 母线电流内环 PI（[A]→占空比），ts 须等于快环周期。 */
    dpc_f32_t        ts;                /**< 快环周期 [s]，范围 [1e-6, 1e-3]。 */
    uint32_t         mode;              /**< DPC_BLDC_MODE_HALL 或 DPC_BLDC_MODE_SENSORLESS。 */
    uint32_t         pole_pairs;        /**< 电机极对数 [1, 128]。 */
    dpc_f32_t        align_duty;        /**< 无感启动预定位占空比 [-]，范围 (0, 0.5]。 */
    uint32_t         align_ticks;       /**< 无感启动预定位持续拍数 [10, 50000]。 */
    dpc_f32_t        ramp_duty;         /**< 无感开环爬坡占空比 [-]，范围 (0, 0.8]。 */
    dpc_f32_t        omega_e_start;     /**< 开环强拖起始电角速度 [rad/s]，> 0。 */
    dpc_f32_t        omega_e_handover;  /**< 开环切入 ZCD 闭环电角速度 [rad/s]，> omega_e_start。 */
    dpc_f32_t        ramp_accel;        /**< 开环强拖电角加速度 [rad/s²]，> 0。 */
    dpc_f32_t        zcd_hyst_v;        /**< 反电势过零检测滞回电压 [V]，≥ 0。 */
    uint32_t         demag_blank_ticks; /**< 换相后续流消磁屏蔽拍数 [1, 500]。 */
    uint32_t         zcd_timeout_ticks; /**< 单步最大允许未过零堵转超时拍数 [20, 200000]。 */
    dpc_f32_t        speed_slew;        /**< 速度指令斜坡速率 [rad/s²]，> 0。 */
    dpc_f32_t        speed_limit;       /**< 最大机械角速度指令 [rad/s]，> 0。 */
    dpc_f32_t        i_limit;           /**< 母线电流限幅 [A]，> 0。 */
    dpc_f32_t        i_trip;            /**< 母线过流保护门限 [A]，> i_limit。 */
    dpc_f32_t        bus_min;           /**< 直流母线欠压门限 [V]，> 0。 */
    dpc_f32_t        bus_max;           /**< 直流母线过压门限 [V]，> bus_min。 */
    dpc_f32_t        duty_min;          /**< 最小有效 PWM 占空比 [-]，范围 [0, 0.2]。 */
    dpc_f32_t        duty_max;          /**< 最大有效 PWM 占空比 [-]，范围 [0.2, 0.98]。 */
    uint8_t          hall_map[8];       /**< 可选霍尔码→步序[0..5]表（全 0 用默认 5-1-3-2-6-4）。 */
} dpc_mc_bldc_cfg_f32_t;

/** BLDC 六步驱动快环单拍输入。 */
typedef struct
{
    dpc_abc_f32_t v_phase;              /**< 三相端电压采样 [V]（无感模式检测悬空相反电势过零用）。 */
    dpc_f32_t     i_bus;                /**< 直流母线/下桥共源采样电流 [A]。 */
    dpc_f32_t     vdc;                  /**< 直流母线电压 [V]。 */
    dpc_f32_t     omega_m_ref;          /**< 目标机械角速度 [rad/s]（符号决定正反转，无感仅正转）。 */
    uint32_t      hall_code;            /**< 3 位霍尔状态（bit0=HA, bit1=HB, bit2=HC；1..6 有效）。 */
    uint32_t      sample_valid;         /**< ADC 采样有效为 1。 */
    uint32_t      interlock_ok;         /**< 硬件互锁正常为 1。 */
    uint32_t      enable;               /**< 软件使能 0 或 1。 */
} dpc_mc_bldc_in_f32_t;

/** BLDC 六步换相门控、占空比与测速输出。 */
typedef struct
{
    dpc_f32_t duty;                     /**< 施加于导通高侧（或互补调制）的 PWM 占空比 [-]。 */
    dpc_f32_t i_bus_ref;                /**< 速度环给出的母线电流参考 [A]。 */
    dpc_f32_t omega_e;                  /**< 估计电角速度 [rad/s]。 */
    dpc_f32_t omega_m;                  /**< 估计机械角速度 [rad/s]。 */
    uint32_t  step;                     /**< 当前六步换相步序 [0..5]。 */
    uint32_t  gate_mask;                /**< 六管导通位掩码（DPC_BLDC_GATE_*），停机/故障为 0。 */
    uint32_t  zcd_detected;             /**< 本步是否已检测到反电势过零（1 是，0 否）。 */
    uint32_t  state;                    /**< DPC_BLDC_STATE_*。 */
    uint32_t  pwm_enable;               /**< 请求 BSP 使能 PWM（1）或封波（0）。 */
    uint32_t  faults;                   /**< 锁存故障位掩码。 */
} dpc_mc_bldc_out_f32_t;

/** BLDC 六步方波驱动运行实例（单写者，零动态分配）。 */
typedef struct
{
    dpc_pi_f32_t   speed_pi;            /**< 速度外环 PI。 */
    dpc_pi_f32_t   current_pi;          /**< 母线电流内环 PI。 */
    dpc_ramp_f32_t speed_ramp;          /**< 速度指令斜坡。 */
    dpc_fault_t    fault;               /**< 故障锁存。 */
    dpc_f32_t      ts;                  /**< 快环周期 [s]。 */
    dpc_f32_t      align_duty;          /**< 预定位占空比。 */
    dpc_f32_t      ramp_duty;           /**< 强拖占空比。 */
    dpc_f32_t      omega_e_start;       /**< 强拖起始电角速度 [rad/s]。 */
    dpc_f32_t      omega_e_handover;    /**< 切入闭环电角速度 [rad/s]。 */
    dpc_f32_t      ramp_accel;          /**< 强拖加速度 [rad/s²]。 */
    dpc_f32_t      zcd_hyst_v;          /**< 过零滞回电压 [V]。 */
    dpc_f32_t      speed_limit;         /**< 机械角速度上限 [rad/s]。 */
    dpc_f32_t      i_limit;             /**< 限流 [A]。 */
    dpc_f32_t      i_trip;              /**< 过流跳闸 [A]。 */
    dpc_f32_t      bus_min;             /**< 欠压 [V]。 */
    dpc_f32_t      bus_max;             /**< 过压 [V]。 */
    dpc_f32_t      duty_min;            /**< 最小占空比。 */
    dpc_f32_t      duty_max;            /**< 最大占空比。 */
    dpc_f32_t      omega_e_est;         /**< 估计电角速度 [rad/s]。 */
    dpc_f32_t      ramp_angle;          /**< 开环步内积分角 [rad]。 */
    dpc_f32_t      step_period_f;       /**< 平滑后的 60° 步周期 [拍]。 */
    uint32_t       mode;                /**< HALL / SENSORLESS。 */
    uint32_t       pole_pairs;          /**< 极对数。 */
    uint32_t       align_ticks;         /**< 预定位拍数。 */
    uint32_t       demag_blank;         /**< 消磁屏蔽拍数。 */
    uint32_t       zcd_timeout;         /**< 过零超时拍数。 */
    uint32_t       state;               /**< 状态机阶段。 */
    uint32_t       step;                /**< 当前步序 [0..5]。 */
    uint32_t       prev_hall;           /**< 上拍霍尔码。 */
    uint32_t       ticks_in_step;       /**< 本步已运行拍数。 */
    uint32_t       zcd_found;           /**< 本步是否已过零。 */
    uint32_t       comm_countdown;      /**< 过零后 30° 延时换相倒计时 [拍]。 */
    int32_t        direction;           /**< 当前转向（+1 正转，-1 反转）。 */
    uint32_t       ready;               /**< 初始化就绪。 */
    uint32_t       armed;               /**< 上拍使能状态。 */
    uint8_t        hall_map[8];         /**< 生效的 3 位霍尔码→步序[0..5]查找表（非法码为 0xFF）。 */
} dpc_mc_bldc_f32_t;

/** @brief 初始化 BLDC 六步方波驱动器；失败清零实例。 */
dpc_status_t dpc_mc_bldc_init_f32(dpc_mc_bldc_f32_t *bldc, const dpc_mc_bldc_cfg_f32_t *cfg);

/** @brief 快环单拍执行霍尔/无感 ZCD 六步换相与速度/母线电流双环调速。
 *  @note 半桥硬件死区、防上下管直通互锁与硬件逐波限流必须由外部驱动器与硬件独立保证。
 */
void dpc_mc_bldc_fast_step_f32(dpc_mc_bldc_f32_t *bldc, const dpc_mc_bldc_in_f32_t *in, dpc_mc_bldc_out_f32_t *out);

/** @brief 确认停机（enable=0）后清除故障锁存。 */
dpc_status_t dpc_mc_bldc_clear_f32(dpc_mc_bldc_f32_t *bldc);

#ifdef __cplusplus
}
#endif
#endif
