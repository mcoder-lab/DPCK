/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_grid_tie_f32.h
 *  @brief 三相并网两电平电流控制：SRF-PLL、dq 解耦、SVPWM 和 LCL 电容电流阻尼。
 */
#ifndef DPC_GRID_TIE_F32_H
#define DPC_GRID_TIE_F32_H
#include "L2/ctrl/observer/dpc_srf_pll_f32.h"
#include "L2/pe/modulation/dpc_svpwm_f32.h"
#include "L2/pe/protect/dpc_fault.h"
#ifdef __cplusplus
extern "C" {
#endif

/** 三相并网电流环，网侧仅允许运行在外部防孤岛/接触器已许可的条件下。 */
typedef struct
{
    dpc_srf_pll_cfg_f32_t pll;            /**< 三相基波 PLL。ts 必须等于快环采样周期。 */
    dpc_pi_cfg_f32_t      d;              /**< d 轴电流 PI，输入 A、输出 V。 */
    dpc_pi_cfg_f32_t      q;              /**< q 轴电流 PI，输入 A、输出 V。 */
    dpc_f32_t             ts;             /**< 调用周期 [s]，范围 [1e-6,1e-3]。 */
    dpc_f32_t             grid_nominal;   /**< 额定相电压峰值 [V]。 */
    dpc_f32_t             grid_min;       /**< 可并网最低相电压峰值 [V]。 */
    dpc_f32_t             grid_max;       /**< 可并网最高相电压峰值 [V]。 */
    dpc_f32_t             bus_min;        /**< 直流母线下限 [V]。 */
    dpc_f32_t             bus_trip;       /**< 直流母线过压 [V]。 */
    dpc_f32_t             current_trip;   /**< 三相实际采样电流上限 [A]。 */
    dpc_f32_t             current_limit;  /**< 参考电流限制 [A]，须小于跳闸阈值。 */
    dpc_f32_t             reference_slew; /**< dq 电流参考最大变化率 [A/s]。 */
    dpc_f32_t             filter_l;       /**< 网侧等效电感 [H]；LCL 需独立测量电容电流。 */
    dpc_f32_t             active_damping; /**< LCL 电容电流负反馈系数 [V/A]。 */
    dpc_f32_t             ride_reactive;  /**< LVRT/HVRT 附加无功电流增益 [A/V]。 */
    dpc_f32_t             duty_guard;     /**< PWM 每相最小占空比 [0,0.1]。 */
    dpc_f32_t             lock_tol;       /**< q 轴归一化锁定误差上限 [0.005,0.2]。 */
    uint32_t              lock_samples;   /**< 连续锁定采样拍数 [10,20000]。 */
} dpc_grid_tie_cfg_f32_t;

/** 同拍三相电网/电流/电容电流测量，BSP 提供独立并网许可。 */
typedef struct
{
    dpc_abc_f32_t grid_v;                 /**< abc 相电压 [V]。 */
    dpc_abc_f32_t current;                /**< abc 网侧电感实际电流 [A]。 */
    dpc_abc_f32_t capacitor_i;            /**< LCL 电容电流 [A]；L 滤波器置零。 */
    dpc_f32_t     vbus;                   /**< 直流母线电压 [V]。 */
    dpc_f32_t     id_ref;                 /**< 正 d 轴有功电流请求 [A]。 */
    dpc_f32_t     iq_ref;                 /**< q 轴无功电流请求 [A]。 */
    uint32_t      sample_valid;           /**< 同拍 ADC 合格。 */
    uint32_t      grid_valid;             /**< BSP 电网/防孤岛/接触器许可。 */
    uint32_t      interlock_ok;           /**< BSP 硬件互锁正常。 */
    uint32_t      enable;                 /**< 软件运行请求 [0,1]。 */
} dpc_grid_tie_in_f32_t;

/** SVPWM 归一化占空比、dq 监控和故障，PWM 执行交给 BSP。 */
typedef struct
{
    dpc_abc_f32_t duty;                   /**< 三相桥臂占空比，故障时均为 0。 */
    dpc_dq_f32_t  current;                /**< 实测同步坐标系电流 [A]。 */
    dpc_dq_f32_t  voltage;                /**< 实际请求的电压矢量 [V]。 */
    dpc_f32_t     theta;                  /**< PLL 估计角度 [rad]。 */
    dpc_f32_t     omega;                  /**< PLL 估计频率 [rad/s]。 */
    dpc_f32_t     active_p;               /**< 三相基波有功估计 [W]。 */
    dpc_f32_t     reactive_q;             /**< 三相基波无功估计 [var]。 */
    uint32_t      locked;                 /**< 连续 PLL 锁定门限满足。 */
    uint32_t      ride_mode;              /**< 0 正常，1 LVRT，2 HVRT；仅软件反应，不代表电网规范认证。 */
    uint32_t      pwm_enable;             /**< 输出许可。 */
    uint32_t      faults;                 /**< 锁存故障。 */
} dpc_grid_tie_out_f32_t;

/** 单一写者的三相锁相与电流 PI 状态。 */
typedef struct
{
    dpc_srf_pll_f32_t pll;                /**< SRF-PLL。 */
    dpc_pi_f32_t      d;                  /**< d PI。 */
    dpc_pi_f32_t      q;                  /**< q PI。 */
    dpc_fault_t       fault;              /**< 粘滞故障。 */
    dpc_f32_t         inv_grid;           /**< 额定电压峰值倒数 [1/V]。 */
    dpc_f32_t         grid_nominal;       /**< 额定相电压峰值 [V]。 */
    dpc_f32_t         grid_min;           /**< 电网可用低限 [V]。 */
    dpc_f32_t         grid_max;           /**< 电网可用高限 [V]。 */
    dpc_f32_t         bus_min;            /**< 直流低限 [V]。 */
    dpc_f32_t         bus_trip;           /**< 直流过压 [V]。 */
    dpc_f32_t         current_trip;       /**< 采样电流上限 [A]。 */
    dpc_f32_t         current_limit;      /**< 请求电流上限 [A]。 */
    dpc_f32_t         ref_step;           /**< 每拍参考变化上限 [A]。 */
    dpc_f32_t         filter_l;           /**< 网侧电感 [H]。 */
    dpc_f32_t         damping;            /**< LCL 电流阻尼 [V/A]。 */
    dpc_f32_t         reactive;           /**< 低/高电压无功优先增益 [A/V]。 */
    dpc_f32_t         guard;              /**< 最小占空比。 */
    dpc_f32_t         lock_tol;           /**< q 轴锁定误差。 */
    dpc_f32_t         d_ref;              /**< d 电流参考状态。 */
    dpc_f32_t         q_ref;              /**< q 电流参考状态。 */
    uint32_t          lock_count;         /**< 连续锁定累计。 */
    uint32_t          unlock_count;       /**< 已锁定后的连续失锁防抖计数。 */
    uint32_t          was_locked;         /**< 上拍是否已锁定。 */
    uint32_t          lock_samples;       /**< 连续锁定需要拍数。 */
    uint32_t          ready;              /**< 初始化就绪。 */
    uint32_t          armed;              /**< 上一拍使能。 */
} dpc_grid_tie_f32_t;

/** @brief 初始化 SRF-PLL、d/q PI，校验电网/母线/电流限制。 */
dpc_status_t dpc_grid_tie_init_f32(dpc_grid_tie_f32_t *grid, const dpc_grid_tie_cfg_f32_t *cfg);

/** @brief 每拍计算网侧电流、前馈/解耦、LCL 阻尼、LVRT/HVRT 无功请求。
 *  @note 电网解列、防孤岛、继电器时序/并网规范要求必须由 BSP 独立满足。
 */
void dpc_grid_tie_fast_step_f32(dpc_grid_tie_f32_t *grid, const dpc_grid_tie_in_f32_t *in, dpc_grid_tie_out_f32_t *out);

/** @brief 外部先确保停机/电网许可后再清故障。 */
dpc_status_t dpc_grid_tie_clear_f32(dpc_grid_tie_f32_t *grid);
#ifdef __cplusplus
}
#endif
#endif
