/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_llc_fb_f32.h
 *  @brief 全桥 LLC 谐振变换器：高频移相软启动、PFM+PSM 混合调制、半桥切模、轻载 Burst 与同步整流使能。
 */
#ifndef DPC_LLC_FB_F32_H
#define DPC_LLC_FB_F32_H

#include "L2/ctrl/controller/dpc_pi_f32.h"
#include "L2/ctrl/ref/dpc_softstart_f32.h"
#include "L2/pe/modulation/dpc_burst_f32.h"
#include "L2/pe/modulation/dpc_pfm_f32.h"
#include "L2/pe/protect/dpc_fault.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 全桥 LLC 运行模式枚举。 */
#define DPC_LLC_FB_MODE_OFF         0u
#define DPC_LLC_FB_MODE_SOFTSTART   1u
#define DPC_LLC_FB_MODE_PFM         2u
#define DPC_LLC_FB_MODE_PSM         3u
#define DPC_LLC_FB_MODE_HALF_BRIDGE 4u
#define DPC_LLC_FB_MODE_BURST       5u

/** 原边桥拓扑模式（半桥/全桥）。 */
#define DPC_LLC_FB_BRIDGE_HALF 0u
#define DPC_LLC_FB_BRIDGE_FULL 1u

/** 全桥 LLC 配置参数。
 *  @note 电压环 PI 输出为归一化控制量 u ∈ [0, 1]：
 *        u ∈ [0, psm_split) 映射至高频定频移相区（PSM）；
 *        u ∈ [psm_split, 1] 映射至满移相变频区（PFM，f_max→f_min）。
 */
typedef struct
{
    dpc_pi_cfg_f32_t    voltage;           /**< 电压外环 PI，输出必须配置在 [0, 1] 归一化区间。 */
    dpc_pfm_cfg_f32_t   frequency;         /**< PFM 频段与限速，initial 须等于 freq_max。 */
    dpc_burst_cfg_f32_t burst;             /**< 轻载 Burst 滞回配置。 */
    dpc_f32_t           slew;              /**< 电压给定软启动斜率 [V/s]，范围 (0, 1e6]。 */
    dpc_f32_t           v_in_min;          /**< 原边母线欠压门限 [V]，≥ 1e-3。 */
    dpc_f32_t           v_in_max;          /**< 原边母线过压门限 [V]，> v_in_min。 */
    dpc_f32_t           v_out_min;         /**< 副边输出允许最低值 [V]，≥ 0。 */
    dpc_f32_t           v_out_trip;        /**< 副边输出过压锁存 [V]，> v_out_min。 */
    dpc_f32_t           current_trip;      /**< 谐振腔过流绝对门限 [A]，> 0。 */
    dpc_f32_t           inductive_floor;   /**< 保守感性区频率下限 [Hz]，freq_min ≥ inductive_floor。 */
    dpc_f32_t           psm_split;         /**< PSM/PFM 交界归一化点，范围 [0, 0.5]（0 表示纯 PFM）。 */
    dpc_f32_t           psm_min;           /**< PSM 最小有效移相度 [-]，范围 [0.05, 1.0]。 */
    dpc_f32_t           ss_phase_slew;     /**< 软启动期移相展开速率 [1/s]，范围 (0, 1e4]。 */
    dpc_f32_t           sr_enable_load;    /**< 同步整流开启负载阈值 [-]，范围 [0, 1]。 */
    dpc_f32_t           sr_disable_load;   /**< 同步整流关闭负载阈值 [-]，≤ sr_enable_load。 */
    uint32_t            enable_hb_switch;  /**< 允许全桥/半桥切模标志（0 禁切，1 启用）。 */
    dpc_f32_t           hb_enter_psm;      /**< 切入半桥的移相门限 [-]，范围 [psm_min, 0.8]。 */
    dpc_f32_t           hb_exit_freq;      /**< 退出半桥切回全桥的频率门限 [Hz]，(freq_min, freq_max)。 */
    uint32_t            hb_debounce_ticks;/**< 全/半桥切模连续确认拍数 [1, 100000]。 */
} dpc_llc_fb_cfg_f32_t;

/** 全桥 LLC 同拍采样与调度输入。 */
typedef struct
{
    dpc_f32_t vin;                         /**< 原边母线电压 [V]。 */
    dpc_f32_t vout;                        /**< 副边输出电压 [V]。 */
    dpc_f32_t resonant_i;                  /**< 原边谐振腔电流瞬时值 [A]。 */
    dpc_f32_t reference;                   /**< 副边输出目标电压 [V]。 */
    dpc_f32_t load_norm;                   /**< 归一化负载 [0, 1]，用于 Burst 与 SR 门控。 */
    uint32_t  sample_valid;                /**< 本拍 ADC 采样有效为 1。 */
    uint32_t  interlock_ok;                /**< 外部硬件联锁（驱动/温度/TZ）正常为 1。 */
    uint32_t  enable;                      /**< 软件运行使能 0 或 1。 */
} dpc_llc_fb_in_f32_t;

/** 全桥 LLC 快环输出命令（门极死区与 SR 关断延时由 BSP/硬件实施）。 */
typedef struct
{
    dpc_f32_t frequency;                   /**< 原边开关频率 [Hz]。 */
    dpc_f32_t duty;                        /**< 桥臂占空比（固定 0.5，停机归 0）。 */
    dpc_f32_t phase_shift;                 /**< 全桥超前/滞后桥臂移相度 [0, 1]（1.0 = 180° 满导通）。 */
    dpc_f32_t ramp_ref;                    /**< 软启动限速后的电压参考 [V]。 */
    uint32_t  mode;                        /**< 当前工作模式（DPC_LLC_FB_MODE_*）。 */
    uint32_t  bridge_mode;                 /**< 当前原边拓扑（HALF / FULL）。 */
    uint32_t  sr_enable;                   /**< 副边同步整流允许标志（软启/Burst/轻载自动为 0）。 */
    uint32_t  burst_on;                    /**< Burst 导通标志（1 导通，0 休眠）。 */
    uint32_t  pwm_enable;                  /**< 主桥 PWM 使能请求（0 必须立即封波）。 */
    uint32_t  faults;                      /**< 锁存故障位掩码。 */
} dpc_llc_fb_out_f32_t;

/** 全桥 LLC 运行实例（单写者，零动态分配）。 */
typedef struct
{
    dpc_pi_f32_t        voltage;           /**< 归一化电压环 PI。 */
    dpc_pfm_f32_t       frequency;         /**< PFM 频率限速器。 */
    dpc_burst_f32_t     burst;             /**< 轻载 Burst 门控。 */
    dpc_softstart_f32_t start;             /**< 电压软启动斜坡。 */
    dpc_fault_t         fault;             /**< 锁存故障字。 */
    dpc_f32_t           v_in_min;          /**< 输入欠压门限 [V]。 */
    dpc_f32_t           v_in_max;          /**< 输入过压门限 [V]。 */
    dpc_f32_t           v_out_min;         /**< 输出下限 [V]。 */
    dpc_f32_t           v_out_trip;        /**< 输出过压锁存 [V]。 */
    dpc_f32_t           current_trip;      /**< 谐振过流锁存 [A]。 */
    dpc_f32_t           psm_split;         /**< PSM/PFM 分界点 [-]。 */
    dpc_f32_t           psm_min;           /**< 最小移相度 [-]。 */
    dpc_f32_t           ss_phase_step;     /**< 软启动单拍移相增量 [-]。 */
    dpc_f32_t           ss_phase;          /**< 软启动当前移相度 [-]。 */
    dpc_f32_t           sr_enable_load;    /**< SR 开启负载门限 [-]。 */
    dpc_f32_t           sr_disable_load;   /**< SR 关闭负载门限 [-]。 */
    dpc_f32_t           hb_enter_psm;      /**< 进入半桥移相门限 [-]。 */
    dpc_f32_t           hb_exit_freq;      /**< 退出半桥频率门限 [Hz]。 */
    uint32_t            enable_hb_switch;  /**< 允许全/半桥切模。 */
    uint32_t            hb_debounce_ticks; /**< 切模确认拍数。 */
    uint32_t            hb_counter;        /**< 切模防抖计数器。 */
    uint32_t            bridge_mode;       /**< 当前原边桥模式。 */
    uint32_t            ss_done;           /**< 移相软启动完成标志。 */
    uint32_t            sr_active;         /**< SR 滞回状态。 */
    uint32_t            ready;             /**< 初始化完成标志。 */
    uint32_t            armed;             /**< 已观测到运行使能请求。 */
} dpc_llc_fb_f32_t;

/** @brief 初始化全桥 LLC 控制器（PFM/PSM/软启动/Burst/半桥切模与安全门限），失败清零实例。 */
dpc_status_t dpc_llc_fb_init_f32(dpc_llc_fb_f32_t *llc, const dpc_llc_fb_cfg_f32_t *cfg);

/** @brief 全桥 LLC 快环单拍执行（故障检测 + 软启 + Burst + PFM/PSM + SR 门控）。 */
void dpc_llc_fb_fast_step_f32(dpc_llc_fb_f32_t *llc, const dpc_llc_fb_in_f32_t *in, dpc_llc_fb_out_f32_t *out);

/** @brief 停机确认（enable=0）后清除全桥 LLC 故障锁存并复位至高频安全起动点。 */
dpc_status_t dpc_llc_fb_clear_f32(dpc_llc_fb_f32_t *llc);

#ifdef __cplusplus
}
#endif
#endif
