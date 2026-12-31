/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file    buck_cvcc_cla_shared.h
 * @brief   C28x CPU 与 CLA1 双序号无锁共享消息 RAM 协议定义（全 32 位定宽标量，编译期校验 128 字硬件上限）。
 */
#ifndef DPC_BUCK_CVCC_CLA_SHARED_H
#define DPC_BUCK_CVCC_CLA_SHARED_H

#include "L0/core/dpc_types.h"
#include "L2/pe/measure/dpc_adc_cal_f32.h"
#include "L2/pe/protect/dpc_fault.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 低 16 位完全复用 DPCK 标准 DPC_FAULT_*（含 0x0400 DPC_FAULT_HW_TRIP），高 16 位编码板级扩展故障。 */
#define DPC_PSU_FAULT_STD_MASK        UINT32_C(0x0000FFFF)
#define DPC_PSU_FAULT_USR_OVP         UINT32_C(0x00010000) /**< 用户可编程输出过压保护触发。 */
#define DPC_PSU_FAULT_USR_OCP         UINT32_C(0x00020000) /**< 用户可编程输出过流保护触发。 */
#define DPC_PSU_FAULT_USR_OPP         UINT32_C(0x00040000) /**< 用户可编程输出过功率保护触发。 */
#define DPC_PSU_FAULT_PHASE_IMBALANCE UINT32_C(0x00080000) /**< 三相稳态严重不均流保护触发。 */
#define DPC_PSU_FAULT_BOOT_OFFSET     UINT32_C(0x00200000) /**< 上电电流传感器零偏超出物理合理窗口。 */
#define DPC_PSU_FAULT_CLA_HEARTBEAT   UINT32_C(0x00400000) /**< CLA1 50 kHz 快环实时心跳停滞。 */

/** CPU 写、CLA1 读的控制设定与预计算离散参数快照（CpuToCla1MsgRAM 容量上限 128 个 16 位字）。 */
typedef struct
{
    uint32_t          write_seq_begin;      /**< 双序号写锁起点：CPU 更新前递增。 */
    uint32_t          run_enable;           /**< 功率级闭环发波许可（0 禁波复位，1 闭环运行）。 */
    uint32_t          clear_fault_seq;      /**< 停机确认后递增请求 CLA 清除锁存故障。 */
    uint32_t          mode;                 /**< 0 = CV 恒压优先，1 = CC 恒流优先。 */
    dpc_f32_t         v_ref;                /**< 目标输出电压或限压上限 [V]。 */
    dpc_f32_t         i_limit;              /**< 经恒功率包络折算后的目标电流或限流上限 [A]。 */
    dpc_adc_cal_f32_t cal_vbus;             /**< 输入母线电压线性标定。 */
    dpc_adc_cal_f32_t cal_vout;             /**< 远端输出电压线性标定。 */
    dpc_adc_cal_f32_t cal_iout;             /**< 总输出电流线性标定。 */
    dpc_adc_cal_f32_t cal_iph[3];           /**< 三相电感电流线性标定。 */
    dpc_f32_t         v_slew_step;          /**< 电压每拍斜坡步长 [V/拍]。 */
    dpc_f32_t         i_slew_step;          /**< 电流每拍斜坡步长 [A/拍]。 */
    dpc_f32_t         kp_v;                 /**< 恒压外环 Kp。 */
    dpc_f32_t         ki_ts_v;              /**< 恒压外环离散 Ki*Ts。 */
    dpc_f32_t         kp_i;                 /**< 恒流外环 Kp。 */
    dpc_f32_t         ki_ts_i;              /**< 恒流外环离散 Ki*Ts。 */
    dpc_f32_t         kp_ph;                /**< 分相电流内环 Kp。 */
    dpc_f32_t         ki_ts_ph;             /**< 分相电流内环离散 Ki*Ts。 */
    dpc_f32_t         i_total_max;          /**< 外环总电感电流指令上限 [A]。 */
    dpc_f32_t         telem_lpf_alpha;      /**< 遥测一阶平滑滤波系数 [-]。 */
    uint32_t          ovp_enable;           /**< 用户可编程 OVP 使能 0/1。 */
    dpc_f32_t         ovp_trip;             /**< 用户可编程 OVP 门限 [V]。 */
    uint32_t          ovp_samples;          /**< 用户可编程 OVP 消抖拍数。 */
    uint32_t          ocp_enable;           /**< 用户可编程 OCP 使能 0/1。 */
    dpc_f32_t         ocp_trip;             /**< 用户可编程 OCP 门限 [A]。 */
    uint32_t          ocp_samples;          /**< 用户可编程 OCP 消抖拍数。 */
    uint32_t          opp_enable;           /**< 用户可编程 OPP 使能 0/1。 */
    dpc_f32_t         opp_trip;             /**< 用户可编程 OPP 门限 [W]。 */
    uint32_t          opp_samples;          /**< 用户可编程 OPP 消抖拍数。 */
    dpc_f32_t         startup_v_step;       /**< CV S 曲线归一化步幅 [1/拍]。 */
    dpc_f32_t         startup_i_step;       /**< CC S 曲线归一化步幅 [1/拍]。 */
    dpc_f32_t         startup_v_rise_limit; /**< CV S 曲线单拍最大升压步长 [V/拍]。 */
    dpc_f32_t         startup_i_rise_limit; /**< CC S 曲线单拍最大升流步长 [A/拍]。 */
    uint32_t          write_seq_end;        /**< 双序号写锁终点：写完所有字段后置等于 write_seq_begin。 */
} dpc_psu_cpu_to_cla_t;

/** CLA1 写、CPU 读的 50 kHz 实时遥测、保护状态与硬件周期统计（Cla1ToCpuMsgRAM 容量上限 128 个 16 位字）。 */
typedef struct
{
    uint32_t  telemetry_seq_begin;  /**< 双序号写锁起点：CLA 更新前递增。 */
    uint32_t  applied_param_seq;    /**< CLA 当前已生效的参数版本号。 */
    uint32_t  ack_clear_fault_seq;  /**< CLA 已执行的清故障序号回执。 */
    uint32_t  raw_vbus;             /**< ADCB 母线电压 12-bit 原始码值。 */
    uint32_t  raw_vout;             /**< ADCA 输出电压 16-bit 差分原始码值。 */
    uint32_t  raw_iout;             /**< ADCA 输出电流 16-bit 差分原始码值。 */
    uint32_t  raw_iph[3];           /**< ADCB 三相电感电流 12-bit 原始码值。 */
    dpc_f32_t v_bus;                /**< 母线电压物理值 [V]。 */
    dpc_f32_t v_out;                /**< 远端输出电压瞬时值 [V]。 */
    dpc_f32_t i_out;                /**< 总输出电流瞬时值 [A]。 */
    dpc_f32_t i_ph[3];              /**< 三相电感电流瞬时值 [A]。 */
    dpc_f32_t v_out_flt;            /**< 低通平滑输出电压 [V]。 */
    dpc_f32_t i_out_flt;            /**< 低通平滑输出电流 [A]。 */
    dpc_f32_t p_out;                /**< 瞬时输出有功功率 [W]。 */
    dpc_f32_t duty[3];              /**< 三相当前归一化占空比 [-]。 */
    dpc_f32_t v_cmd;                /**< 当前软启动电压指令轨迹 [V]。 */
    dpc_f32_t i_total_ref;          /**< 外环输出的总电感电流参考 [A]。 */
    uint32_t  reg_state;            /**< DPC_BUCK_CVCC_STATE_* 当前状态。 */
    uint32_t  pwm_active;           /**< CLA 三态状态机已进入 RUNNING 发波态标志 0/1。 */
    uint32_t  fault_bits;           /**< 综合锁存故障位掩码（DPC_FAULT_* | DPC_PSU_FAULT_*）。 */
    uint32_t  cla_task_ticks;       /**< 最近一拍 CLA1 计算耗时（200 MHz SYSCLK 周期数）。 */
    uint32_t  cla_wcet_ticks;       /**< 历史最大 CLA1 计算耗时峰值（WCET 周期数）。 */
    uint32_t  cla_task_total_count; /**< Task 1 累计触发总拍数（含禁波期）。 */
    uint32_t  cla_entry_stamp;      /**< 本拍入口 eCAP1 32 位时间戳。 */
    uint32_t  cla_period_min;       /**< 相邻任务触发最小周期计数（标称 4000 @ 50 kHz）。 */
    uint32_t  cla_period_max;       /**< 相邻任务触发最大周期计数。 */
    uint32_t  cla_gap_count;        /**< 触发间隔 > 6000 周期的异常缺拍计数。 */
    uint32_t  cla_short_count;      /**< 触发间隔 < 2000 周期的异常短拍计数。 */
    uint32_t  sample_valid;         /**< 本拍全部 ADC 采样未触及量程端点标志 0/1。 */
    uint32_t  main_mode;            /**< 当前主模式 0=CV, 1=CC。 */
    uint32_t  limit_reason;         /**< DPC_BUCK_CVCC_LIMIT_* 副环接管原因。 */
    uint32_t  telemetry_seq_end;    /**< 双序号写锁终点：写完后置等于 telemetry_seq_begin。 */
} dpc_psu_cla_to_cpu_t;

DPC_STATIC_ASSERT(sizeof(dpc_psu_cpu_to_cla_t) * CHAR_BIT <= 128u * 16u, dpc_psu_cpu_to_cla_fits_msgram);
DPC_STATIC_ASSERT(sizeof(dpc_psu_cla_to_cpu_t) * CHAR_BIT <= 128u * 16u, dpc_psu_cla_to_cpu_fits_msgram);

extern volatile dpc_psu_cpu_to_cla_t g_dpc_psu_cpu_to_cla;
extern volatile dpc_psu_cla_to_cpu_t g_dpc_psu_cla_to_cpu;

#if defined(__TMS320C28XX__) || defined(__TMS320C28XX_CLA__)
__interrupt void dpc_psu_cla1_task1(void);
#endif

#ifdef __cplusplus
}
#endif

#endif /* DPC_BUCK_CVCC_CLA_SHARED_H */
