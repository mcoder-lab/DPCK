/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_vienna_pfc_f32.h
 *  @brief 三相三电平 Vienna 整流器：SRF-PLL 锁相、总母线外环、分裂母线中点电位平衡零序注入与 dq 解耦电流内环。
 */
#ifndef DPC_VIENNA_PFC_F32_H
#define DPC_VIENNA_PFC_F32_H

#include "L1/dsp/dpc_transform_f32.h"
#include "L2/ctrl/controller/dpc_pi_f32.h"
#include "L2/ctrl/observer/dpc_srf_pll_f32.h"
#include "L2/pe/protect/dpc_fault.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 三相三电平 Vienna 整流器配置参数。 */
typedef struct
{
    dpc_srf_pll_cfg_f32_t pll;               /**< 三相 SRF-PLL 配置，ts 须等于快环周期。 */
    dpc_pi_cfg_f32_t      vbus_pi;           /**< 总直流母线电压外环 PI（[V]→[A]），ts 须等于快环周期。 */
    dpc_pi_cfg_f32_t      np_pi;             /**< 中点电位平衡 PI（[V]→[-] 零序注入），ts 须等于快环周期。 */
    dpc_pi_cfg_f32_t      id_pi;             /**< d 轴有功电流内环 PI（[A]→[V]），ts 须等于快环周期。 */
    dpc_pi_cfg_f32_t      iq_pi;             /**< q 轴无功电流内环 PI（[A]→[V]），ts 须等于快环周期。 */
    dpc_f32_t             ts;                /**< 快环周期 [s]，范围 [1e-6, 1e-3]。 */
    dpc_f32_t             grid_nominal;      /**< 额定相电压峰值 [V]（如 380Vrms 线电压对应 311.1 V）。 */
    dpc_f32_t             grid_min;          /**< 允许并网最低相电压峰值 [V]。 */
    dpc_f32_t             grid_max;          /**< 允许并网最高相电压峰值 [V]。 */
    dpc_f32_t             bus_min;           /**< 总直流母线欠压门限 [V]，≥ 1.75*grid_nominal。 */
    dpc_f32_t             bus_trip;          /**< 总直流母线过压门限 [V]，> bus_min。 */
    dpc_f32_t             half_bus_trip;     /**< 单侧分裂母线（正/负）过压门限 [V]，> 0.5*bus_min。 */
    dpc_f32_t             np_imbalance_trip; /**< 分裂母线压差 |v_pos - v_neg| 保护门限 [V]，> 0。 */
    dpc_f32_t             np_inject_limit;   /**< 中点平衡零序注入幅值限幅 [-]，范围 [0, 0.35]。 */
    dpc_f32_t             current_limit;     /**< d 轴有功电流参考上限 [A]，> 0。 */
    dpc_f32_t             iq_limit;          /**< q 轴无功电流参考幅值上限 [A]，[0, 0.5*current_limit]。 */
    dpc_f32_t             current_trip;      /**< 三相电感过流保护门限 [A]，> current_limit。 */
    dpc_f32_t             v_ref_slew;        /**< 直流母线参考电压斜坡速率 [V/s]，> 0。 */
    dpc_f32_t             boost_l;           /**< 网侧升压电感 L [H]，范围 [1e-6, 1]。 */
    dpc_f32_t             duty_guard;        /**< Vienna 开关最小/最大占空比留边 [-]，范围 [0, 0.1]。 */
    dpc_f32_t             lock_tol;          /**< PLL 锁定 q 轴归一化误差门限 [0.005, 0.2]。 */
    uint32_t              lock_samples;      /**< PLL 连续锁定确认拍数 [10, 20000]。 */
} dpc_vienna_pfc_cfg_f32_t;

/** 三相三电平 Vienna 整流器同拍采样与调度输入。 */
typedef struct
{
    dpc_abc_f32_t grid_v;                    /**< 三相电网相电压 [V]。 */
    dpc_abc_f32_t current;                   /**< 三相输入电感电流 [A]（流入整流器为正）。 */
    dpc_f32_t     v_dc_pos;                  /**< 上侧分裂母线电容电压 [V]。 */
    dpc_f32_t     v_dc_neg;                  /**< 下侧分裂母线电容电压 [V]。 */
    dpc_f32_t     v_dc_ref;                  /**< 总直流母线目标电压 [V]。 */
    dpc_f32_t     iq_ref;                    /**< q 轴无功电流微调参考 [A]（单位功率因数置 0）。 */
    uint32_t      sample_valid;              /**< 同拍 ADC 有效为 1。 */
    uint32_t      grid_valid;                /**< 外部电网与软启预充许可为 1。 */
    uint32_t      interlock_ok;              /**< 硬件互锁与散热状态正常为 1。 */
    uint32_t      enable;                    /**< 软件运行请求 0 或 1。 */
} dpc_vienna_pfc_in_f32_t;

/** 三相三电平 Vienna 整流器占空比、中点平衡与运行监控输出。 */
typedef struct
{
    dpc_abc_f32_t duty_sw;                   /**< 三相 Vienna 双向开关导通占空比 1-|m| [-]，故障归 0。 */
    dpc_abc_f32_t mod_abc;                   /**< 三相带零序注入的归一化调制波 m_abc [-]。 */
    dpc_dq_f32_t  current_dq;                /**< 同步旋转坐标系实测电流 [A]。 */
    dpc_f32_t     v_dc;                      /**< 总直流母线电压 v_dc_pos + v_dc_neg [V]。 */
    dpc_f32_t     v_np_err;                  /**< 分裂母线中点压差 v_dc_pos - v_dc_neg [V]。 */
    dpc_f32_t     m_np;                      /**< 中点电位平衡零序注入量 [-]。 */
    dpc_f32_t     id_ref;                    /**< 外环输出的有功电流参考 [A]。 */
    dpc_f32_t     theta;                     /**< SRF-PLL 估计电网电角度 [rad]。 */
    dpc_f32_t     omega;                     /**< SRF-PLL 估计电网角频率 [rad/s]。 */
    dpc_f32_t     active_p;                  /**< 三相输入基波有功功率 [W]。 */
    dpc_f32_t     reactive_q;                /**< 三相输入基波无功功率 [var]。 */
    uint32_t      i_polarity_mask;           /**< 三相电流正极性掩码（bit0=A, bit1=B, bit2=C）。 */
    uint32_t      locked;                    /**< PLL 连续锁定标志（1 已锁定，0 跟踪中）。 */
    uint32_t      pwm_enable;                /**< 请求 BSP 使能 PWM（1）或封波（0）。 */
    uint32_t      faults;                    /**< 锁存故障位掩码。 */
} dpc_vienna_pfc_out_f32_t;

/** 三相三电平 Vienna 整流器运行实例（单写者，零动态分配）。 */
typedef struct
{
    dpc_srf_pll_f32_t pll;                   /**< SRF-PLL 状态。 */
    dpc_pi_f32_t      vbus_pi;               /**< 总母线电压外环 PI。 */
    dpc_pi_f32_t      np_pi;                 /**< 中点电位平衡 PI。 */
    dpc_pi_f32_t      id_pi;                 /**< d 轴电流内环 PI。 */
    dpc_pi_f32_t      iq_pi;                 /**< q 轴电流内环 PI。 */
    dpc_fault_t       fault;                 /**< 故障锁存。 */
    dpc_f32_t         inv_grid;              /**< 1 / grid_nominal。 */
    dpc_f32_t         grid_min;              /**< 电网低限 [V]。 */
    dpc_f32_t         grid_max;              /**< 电网高限 [V]。 */
    dpc_f32_t         bus_min;               /**< 总母线低限 [V]。 */
    dpc_f32_t         bus_trip;              /**< 总母线过压 [V]。 */
    dpc_f32_t         half_bus_trip;         /**< 单侧分裂母线过压 [V]。 */
    dpc_f32_t         np_imbalance_trip;     /**< 中点失衡跳闸 [V]。 */
    dpc_f32_t         np_inject_limit;       /**< 零序注入限幅 [-]。 */
    dpc_f32_t         current_limit;         /**< d 轴电流限幅 [A]。 */
    dpc_f32_t         iq_limit;              /**< q 轴电流限幅 [A]。 */
    dpc_f32_t         current_trip;          /**< 过流跳闸 [A]。 */
    dpc_f32_t         v_ref_step;            /**< 母线参考每拍最大变化 [V]。 */
    dpc_f32_t         boost_l;               /**< 升压电感 [H]。 */
    dpc_f32_t         guard;                 /**< 占空比留边 [-]。 */
    dpc_f32_t         lock_tol;              /**< PLL 锁定容差。 */
    dpc_f32_t         v_ref_track;           /**< 斜坡跟踪中的母线电压参考 [V]。 */
    uint32_t          lock_samples;          /**< 连续锁定需求拍数。 */
    uint32_t          lock_count;            /**< 当前连续锁定拍数。 */
    uint32_t          unlock_count;          /**< 已锁定后的连续失锁防抖计数。 */
    uint32_t          was_locked;            /**< 上拍是否已锁定。 */
    uint32_t          ready;                 /**< 初始化就绪。 */
    uint32_t          armed;                 /**< 上拍使能状态。 */
} dpc_vienna_pfc_f32_t;

/** @brief 初始化三相 Vienna 整流器控制器；参数非法时清零实例。 */
dpc_status_t dpc_vienna_pfc_init_f32(dpc_vienna_pfc_f32_t *vienna, const dpc_vienna_pfc_cfg_f32_t *cfg);

/** @brief 快环单拍执行 SRF-PLL 锁相、总压外环、中点平衡零序注入及三相解耦电流内环。
 *  @note 预充继电器时序、硬件过流/过压封波、相序检测与并网谐波认证必须由外部硬件与系统级逻辑独立保证。
 */
void dpc_vienna_pfc_fast_step_f32(dpc_vienna_pfc_f32_t *vienna, const dpc_vienna_pfc_in_f32_t *in,
                                  dpc_vienna_pfc_out_f32_t *out);

/** @brief 确认停机（enable=0）后清除故障锁存。 */
dpc_status_t dpc_vienna_pfc_clear_f32(dpc_vienna_pfc_f32_t *vienna);

#ifdef __cplusplus
}
#endif
#endif
