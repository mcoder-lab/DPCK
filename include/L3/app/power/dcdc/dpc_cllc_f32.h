/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_cllc_f32.h
 *  @brief 双向 CLLC 谐振变换器：正反向 PFM+PSM 混合调制、换向死区消磁驻留与原/副边同步整流门控。
 */
#ifndef DPC_CLLC_F32_H
#define DPC_CLLC_F32_H

#include "L2/ctrl/controller/dpc_pi_f32.h"
#include "L2/ctrl/ref/dpc_softstart_f32.h"
#include "L2/pe/modulation/dpc_pfm_f32.h"
#include "L2/pe/protect/dpc_fault.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 双向 CLLC 功率流方向。 */
#define DPC_CLLC_DIR_FORWARD 0u /**< 正向：原边(高压) → 副边(低压)，控 v_sec。 */
#define DPC_CLLC_DIR_REVERSE 1u /**< 反向：副边(低压) → 原边(高压)，控 v_pri。 */

/** 双向 CLLC 运行状态。 */
#define DPC_CLLC_STATE_OFF        0u
#define DPC_CLLC_STATE_FORWARD    1u
#define DPC_CLLC_STATE_REVERSE    2u
#define DPC_CLLC_STATE_DEAD_DWELL 3u /**< 换向消磁封波驻留，防止原/副边桥直通或反向冲击。 */

/** 双向 CLLC 配置参数。 */
typedef struct
{
    dpc_pi_cfg_f32_t  voltage;                /**< 归一化电压环 PI，输出必须限定在 [0, 1]。 */
    dpc_pfm_cfg_f32_t frequency;              /**< PFM 频段与限速，initial 须等于 freq_max。 */
    dpc_f32_t         slew;                   /**< 电压给定软启动斜率 [V/s]，范围 (0, 1e6]。 */
    dpc_f32_t         v_pri_min;              /**< 原边允许最低电压 [V]，≥ 1e-3。 */
    dpc_f32_t         v_pri_trip;             /**< 原边过压锁存门限 [V]，> v_pri_min。 */
    dpc_f32_t         v_sec_min;              /**< 副边允许最低电压 [V]，≥ 1e-3。 */
    dpc_f32_t         v_sec_trip;             /**< 副边过压锁存门限 [V]，> v_sec_min。 */
    dpc_f32_t         i_pri_trip;             /**< 原边谐振过流锁存 [A]，> 0。 */
    dpc_f32_t         i_sec_trip;             /**< 副边谐振过流锁存 [A]，> 0。 */
    dpc_f32_t         inductive_floor;        /**< 保守感性区频率下限 [Hz]，freq_min ≥ inductive_floor。 */
    dpc_f32_t         psm_split;              /**< PSM/PFM 交界归一化点，范围 [0, 0.5]。 */
    dpc_f32_t         psm_min;                /**< PSM 最小有效移相度 [-]，范围 [0.05, 1.0]。 */
    dpc_f32_t         sr_enable_load;         /**< 同步整流开启负载门限 [-]，范围 [0, 1]。 */
    dpc_f32_t         sr_disable_load;        /**< 同步整流关闭负载门限 [-]，≤ sr_enable_load。 */
    uint32_t          reversal_dwell_ticks;   /**< 正/反向切换消磁驻留拍数 [1, 100000]。 */
} dpc_cllc_cfg_f32_t;

/** 双向 CLLC 同拍采样与方向输入。 */
typedef struct
{
    dpc_f32_t v_pri;                          /**< 原边母线电压 [V]。 */
    dpc_f32_t v_sec;                          /**< 副边母线电压 [V]。 */
    dpc_f32_t i_pri;                          /**< 原边谐振电流 [A]。 */
    dpc_f32_t i_sec;                          /**< 副边谐振电流 [A]。 */
    dpc_f32_t reference;                      /**< 目标侧电压设定 [V]（正向控 v_sec，反向控 v_pri）。 */
    dpc_f32_t load_norm;                      /**< 归一化负载 [0, 1]，用于 SR 门控。 */
    uint32_t  direction;                      /**< 方向命令：DPC_CLLC_DIR_FORWARD 或 DPC_CLLC_DIR_REVERSE。 */
    uint32_t  sample_valid;                   /**< ADC 有效为 1。 */
    uint32_t  interlock_ok;                   /**< 外部硬件联锁正常为 1。 */
    uint32_t  enable;                         /**< 软件使能 0 或 1。 */
} dpc_cllc_in_f32_t;

/** 双向 CLLC 快环输出。 */
typedef struct
{
    dpc_f32_t frequency;                      /**< 开关频率 [Hz]。 */
    dpc_f32_t duty;                           /**< 主动桥臂占空比（固定 0.5，停机或换向驻留归 0）。 */
    dpc_f32_t phase_shift;                    /**< 主动桥全桥移相度 [0, 1]。 */
    dpc_f32_t ramp_ref;                       /**< 软启动限速后的目标电压 [V]。 */
    uint32_t  state;                          /**< 运行状态（DPC_CLLC_STATE_*）。 */
    uint32_t  active_dir;                     /**< 当前实际执行方向（FORWARD / REVERSE）。 */
    uint32_t  pri_pwm_en;                     /**< 原边桥主动发波使能（仅正向运行为 1）。 */
    uint32_t  sec_pwm_en;                     /**< 副边桥主动发波使能（仅反向运行为 1）。 */
    uint32_t  pri_sr_enable;                  /**< 原边桥同步整流允许（仅反向轻载以上为 1）。 */
    uint32_t  sec_sr_enable;                  /**< 副边桥同步整流允许（仅正向轻载以上为 1）。 */
    uint32_t  pwm_enable;                     /**< 总 PWM 使能标志（换向驻留与故障时为 0）。 */
    uint32_t  faults;                         /**< 锁存故障位掩码。 */
} dpc_cllc_out_f32_t;

/** 双向 CLLC 运行实例（单写者，零动态分配）。 */
typedef struct
{
    dpc_pi_f32_t        voltage;              /**< 归一化电压环 PI。 */
    dpc_pfm_f32_t       frequency;            /**< PFM 频率限速器。 */
    dpc_softstart_f32_t start;                /**< 电压软启动斜坡。 */
    dpc_fault_t         fault;                /**< 故障锁存。 */
    dpc_f32_t           v_pri_min;            /**< 原边最低电压 [V]。 */
    dpc_f32_t           v_pri_trip;           /**< 原边过压锁存 [V]。 */
    dpc_f32_t           v_sec_min;            /**< 副边最低电压 [V]。 */
    dpc_f32_t           v_sec_trip;           /**< 副边过压锁存 [V]。 */
    dpc_f32_t           i_pri_trip;           /**< 原边过流门限 [A]。 */
    dpc_f32_t           i_sec_trip;           /**< 副边过流门限 [A]。 */
    dpc_f32_t           psm_split;            /**< PSM/PFM 交界点 [-]。 */
    dpc_f32_t           psm_min;              /**< 最小移相度 [-]。 */
    dpc_f32_t           sr_enable_load;       /**< SR 开启门限 [-]。 */
    dpc_f32_t           sr_disable_load;      /**< SR 关闭门限 [-]。 */
    uint32_t            reversal_dwell_ticks; /**< 换向消磁驻留拍数。 */
    uint32_t            dwell_counter;        /**< 当前驻留倒计时拍数。 */
    uint32_t            active_dir;           /**< 当前锁定功率流方向。 */
    uint32_t            dir_init;             /**< 方向与预偏置初始化标记。 */
    uint32_t            sr_active;            /**< 同步整流滞回状态。 */
    uint32_t            ready;                /**< 初始化完成。 */
    uint32_t            armed;                /**< 已观测运行请求。 */
} dpc_cllc_f32_t;

/** @brief 初始化双向 CLLC 控制器（PFM/PSM、双侧保护门限与换向消磁拍数），失败清零实例。 */
dpc_status_t dpc_cllc_init_f32(dpc_cllc_f32_t *cllc, const dpc_cllc_cfg_f32_t *cfg);

/** @brief 双向 CLLC 快环单拍执行（故障检测 + 换向死区消磁 + PFM/PSM + 主/从桥互斥 SR 门控）。 */
void dpc_cllc_fast_step_f32(dpc_cllc_f32_t *cllc, const dpc_cllc_in_f32_t *in, dpc_cllc_out_f32_t *out);

/** @brief 停机确认（enable=0）后清除双向 CLLC 故障锁存。 */
dpc_status_t dpc_cllc_clear_f32(dpc_cllc_f32_t *cllc);

#ifdef __cplusplus
}
#endif
#endif
