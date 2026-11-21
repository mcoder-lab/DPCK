/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_mppt_f32.h
 *  @brief 光伏 MPPT 控制：扰动观察（P&O）、变步长电导增量（INC）、局部遮挡全局扫描与限功率回退。
 */
#ifndef DPC_MPPT_F32_H
#define DPC_MPPT_F32_H

#include "L1/dsp/dpc_lpf1_f32.h"
#include "L2/ctrl/ref/dpc_ramp_f32.h"
#include "L2/pe/protect/dpc_fault.h"

#ifdef __cplusplus
extern "C" {
#endif

/** MPPT 追踪算法选择。 */
#define DPC_MPPT_ALGO_PO 0u
#define DPC_MPPT_ALGO_INC 1u

/** MPPT 运行状态。 */
#define DPC_MPPT_STATE_OFF 0u
#define DPC_MPPT_STATE_TRACK 1u
#define DPC_MPPT_STATE_SCAN 2u
#define DPC_MPPT_STATE_CURTAIL 3u
#define DPC_MPPT_STATE_FAULT 4u

/** 光伏 MPPT 配置参数。 */
typedef struct
{
    dpc_f32_t ts;                /**< 步进调用周期 [s]，范围 [1e-5, 0.1]。 */
    uint32_t  update_div;        /**< MPPT 决策分频系数 [1, 10000]（步进调用次/次决策）。 */
    uint32_t  algo;              /**< DPC_MPPT_ALGO_PO 或 DPC_MPPT_ALGO_INC。 */
    dpc_f32_t v_min;             /**< PV 电压参考下限 [V]，> 0。 */
    dpc_f32_t v_max;             /**< PV 电压参考上限 [V]，> v_min。 */
    dpc_f32_t v_init;            /**< 启动初始电压参考 [V]，位于 [v_min, v_max]。 */
    dpc_f32_t step_min;          /**< 最小扰动步长 [V]，> 0。 */
    dpc_f32_t step_max;          /**< 最大扰动步长 [V]，≥ step_min。 */
    dpc_f32_t inc_gain;          /**< 变步长 INC 缩放系数 [V·Ω]，范围 [0, 1e4]。 */
    dpc_f32_t power_deadband;    /**< 功率变化死区 [W]，≥ 0（防稳态振荡）。 */
    dpc_f32_t dv_eps;            /**< INC 电压变化判零阈值 [V]，> 0。 */
    dpc_f32_t scan_step_v;       /**< 全局扫描电压步长 [V]，> 0。 */
    uint32_t  scan_period_steps; /**< 周期性全局扫描间隔（MPPT 决策次数，0 关闭自动扫描）。 */
    dpc_f32_t curtail_gain;      /**< 限功率回退比例增益 [V/W]，> 0。 */
    dpc_f32_t v_slew;            /**< 电压参考输出斜坡速率 [V/s]，> 0。 */
    dpc_f32_t filter_tau;        /**< PV 电压/电流一阶低通时间常数 [s]，> 0。 */
    dpc_f32_t v_trip;            /**< PV 过压保护门限 [V]，> v_max。 */
    dpc_f32_t i_trip;            /**< PV 过流保护门限 [A]，> 0。 */
} dpc_mppt_cfg_f32_t;

/** 光伏 MPPT 单拍采样与调度输入。 */
typedef struct
{
    dpc_f32_t v_pv;              /**< 光伏阵列实测电压 [V]。 */
    dpc_f32_t i_pv;              /**< 光伏阵列实测电流 [A]。 */
    dpc_f32_t p_limit;           /**< 限功率上限 [W]（≤ 0 表示不限功，全功率 MPPT）。 */
    uint32_t  trigger_scan;      /**< 外部请求立即触发一次全局扫描（1 触发，0 正常）。 */
    uint32_t  sample_valid;      /**< ADC 采样有效为 1。 */
    uint32_t  interlock_ok;      /**< 外部硬件互锁正常为 1。 */
    uint32_t  enable;            /**< 软件使能请求 0 或 1。 */
} dpc_mppt_in_f32_t;

/** 光伏 MPPT 电压参考与状态输出。 */
typedef struct
{
    dpc_f32_t v_ref;             /**< 斜坡限速后的 PV 电压参考 [V]（送下游 DC-DC 电压环）。 */
    dpc_f32_t v_target;          /**< MPPT 决策目标电压 [V]。 */
    dpc_f32_t p_filt;            /**< 滤波后 PV 瞬时功率 [W]。 */
    dpc_f32_t best_scan_v;       /**< 最近一次全局扫描最优电压 [V]。 */
    dpc_f32_t best_scan_p;       /**< 最近一次全局扫描最大功率 [W]。 */
    uint32_t  state;             /**< DPC_MPPT_STATE_*。 */
    uint32_t  mppt_updated;      /**< 本拍是否执行了 MPPT 决策更新（1 是，0 否）。 */
    uint32_t  ref_valid;         /**< 参考输出有效标志（1 有效，0 停机或故障）。 */
    uint32_t  faults;            /**< 锁存故障位掩码。 */
} dpc_mppt_out_f32_t;

/** 光伏 MPPT 运行实例（单写者，零动态分配）。 */
typedef struct
{
    dpc_lpf1_f32_t v_lpf;        /**< PV 电压滤波。 */
    dpc_lpf1_f32_t i_lpf;        /**< PV 电流滤波。 */
    dpc_ramp_f32_t v_ramp;       /**< 电压参考输出斜坡。 */
    dpc_fault_t    fault;        /**< 故障锁存。 */
    dpc_f32_t      v_min;        /**< 电压下限 [V]。 */
    dpc_f32_t      v_max;        /**< 电压上限 [V]。 */
    dpc_f32_t      v_init;       /**< 初始参考电压 [V]。 */
    dpc_f32_t      step_min;     /**< 最小步长 [V]。 */
    dpc_f32_t      step_max;     /**< 最大步长 [V]。 */
    dpc_f32_t      inc_gain;     /**< INC 变步长增益。 */
    dpc_f32_t      p_deadband;   /**< 功率死区 [W]。 */
    dpc_f32_t      dv_eps;       /**< 电压差分判零门限 [V]。 */
    dpc_f32_t      scan_step_v;  /**< 扫描步长 [V]。 */
    dpc_f32_t      curtail_gain; /**< 限功率回退增益 [V/W]。 */
    dpc_f32_t      v_trip;       /**< 过压跳闸 [V]。 */
    dpc_f32_t      i_trip;       /**< 过流跳闸 [A]。 */
    dpc_f32_t      v_target;     /**< 当前决策目标电压 [V]。 */
    dpc_f32_t      v_prev;       /**< 上次决策 PV 电压 [V]。 */
    dpc_f32_t      i_prev;       /**< 上次决策 PV 电流 [A]。 */
    dpc_f32_t      p_prev;       /**< 上次决策 PV 功率 [W]。 */
    dpc_f32_t      dir;          /**< P&O 扰动方向（+1 或 -1）。 */
    dpc_f32_t      best_scan_v;  /**< 全局扫描记录最优电压 [V]。 */
    dpc_f32_t      best_scan_p;  /**< 全局扫描记录最大功率 [W]。 */
    uint32_t       update_div;   /**< 决策分频系数。 */
    uint32_t       div_cnt;      /**< 分频计数。 */
    uint32_t       algo;         /**< 算法选择。 */
    uint32_t       scan_period;  /**< 自动扫描周期。 */
    uint32_t       scan_timer;   /**< 距上次扫描的决策计数。 */
    uint32_t       scanning;     /**< 扫描进行中标志。 */
    uint32_t       scan_started; /**< 扫描是否已采集首点。 */
    uint32_t       has_prev;     /**< 是否已有历史采样。 */
    uint32_t       state;        /**< 当前保持状态（DPC_MPPT_STATE_*）。 */
    uint32_t       ready;        /**< 初始化就绪。 */
    uint32_t       armed;        /**< 上拍使能状态。 */
} dpc_mppt_f32_t;

/** @brief 初始化光伏 MPPT 控制器；参数非法时清零实例并返回错误码。 */
dpc_status_t dpc_mppt_init_f32(dpc_mppt_f32_t *mppt, const dpc_mppt_cfg_f32_t *cfg);

/** @brief 单拍执行 PV 滤波、过压/过流保护、MPPT 决策/全局扫描/限功及参考斜坡。
 *  @note 防反灌二极管/直流隔离开关及硬件过压保护必须由外部电路独立保证。
 */
void dpc_mppt_fast_step_f32(dpc_mppt_f32_t *mppt, const dpc_mppt_in_f32_t *in, dpc_mppt_out_f32_t *out);

/** @brief 确认停机（enable=0）后清除故障锁存。 */
dpc_status_t dpc_mppt_clear_f32(dpc_mppt_f32_t *mppt);

#ifdef __cplusplus
}
#endif
#endif
