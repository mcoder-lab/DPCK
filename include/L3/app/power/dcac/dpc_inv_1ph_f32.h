/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_inv_1ph_f32.h
 *  @brief 单相全桥逆变器：离网 PR 电压/电流双环与并网 SOGI-PLL 电流环（SPWM 调制）。
 */
#ifndef DPC_INV_1PH_F32_H
#define DPC_INV_1PH_F32_H

#include "L2/ctrl/controller/dpc_pr_f32.h"
#include "L2/ctrl/observer/dpc_sogi_pll_f32.h"
#include "L2/ctrl/ref/dpc_sinegen_f32.h"
#include "L2/ctrl/ref/dpc_softstart_f32.h"
#include "L2/pe/modulation/dpc_spwm_f32.h"
#include "L2/pe/protect/dpc_fault.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 单相逆变器工作模式。 */
#define DPC_INV_1PH_OFFGRID 0u
#define DPC_INV_1PH_GRID_TIE 1u

/** 单相逆变器配置参数。 */
typedef struct
{
    uint32_t               mode;          /**< DPC_INV_1PH_OFFGRID 或 DPC_INV_1PH_GRID_TIE。 */
    uint16_t               spwm_mode;     /**< DPC_SPWM_BIPOLAR 或 DPC_SPWM_UNIPOLAR。 */
    uint16_t               reserved;      /**< 对齐保留位，应置 0。 */
    dpc_f32_t              ts;            /**< 快环周期 [s]，范围 [1e-6, 1e-3]。 */
    dpc_f32_t              freq_hz;       /**< 标称输出/电网频率 [Hz]，范围 [40, 400]。 */
    dpc_f32_t              v_slew;        /**< 离网电压幅值软启动斜率 [V/s]，范围 (0, 1e6]。 */
    dpc_f32_t              bus_min;       /**< 直流母线欠压门限 [V]，≥ 10。 */
    dpc_f32_t              bus_trip;      /**< 直流母线过压门限 [V]，> bus_min 且 ≤ 1e6。 */
    dpc_f32_t              vac_trip;      /**< 交流输出/电网过压峰值门限 [V]，范围 (0, 1e6]。 */
    dpc_f32_t              current_trip;  /**< 滤波电感过流幅值门限 [A]，范围 (0, 1e6]。 */
    dpc_f32_t              current_limit; /**< 电流参考幅值上限 [A]，> 0 且 < current_trip。 */
    dpc_f32_t              duty_guard;    /**< SPWM 最小占空比留边 [-]，范围 [0, 0.1]。 */
    dpc_f32_t              lock_tol;      /**< 并网 SOGI-PLL q 轴锁定容差 [pu]，范围 [0.005, 0.25]。 */
    uint32_t               lock_samples;  /**< 并网连续锁定确认拍数，范围 [10, 20000]。 */
    dpc_pr_cfg_f32_t       v_pr;          /**< 离网电压外环 PR（[V]→电感电流参考 [A]）。 */
    dpc_pr_cfg_f32_t       i_pr;          /**< 电感电流内环 PR（[A]→桥臂电压指令 [V]）。 */
    dpc_sogi_pll_cfg_f32_t pll;           /**< 并网单相 SOGI-PLL 配置（并网模式使用）。 */
} dpc_inv_1ph_cfg_f32_t;

/** 单相逆变器同拍测量与指令输入。 */
typedef struct
{
    dpc_f32_t vbus;                       /**< 直流母线电压 [V]。 */
    dpc_f32_t vac;                        /**< 交流滤波电容/电网瞬时电压 [V]。 */
    dpc_f32_t il;                         /**< 滤波电感瞬时电流 [A]。 */
    dpc_f32_t v_amp_ref;                  /**< 离网电压峰值命令 [V]（离网模式有效）。 */
    dpc_f32_t ip_ref;                     /**< 并网有功电流峰值命令 [A]（并网模式有效）。 */
    dpc_f32_t iq_ref;                     /**< 并网无功电流峰值命令 [A]（并网模式有效）。 */
    uint32_t  sample_valid;               /**< ADC 采样有效为 1。 */
    uint32_t  grid_valid;                 /**< 并网接触器/防孤岛外部许可（并网模式须为 1）。 */
    uint32_t  interlock_ok;               /**< 硬件互锁正常为 1。 */
    uint32_t  enable;                     /**< 软件使能请求 0 或 1。 */
} dpc_inv_1ph_in_f32_t;

/** 单相逆变器调制与状态输出。 */
typedef struct
{
    dpc_spwm_1ph_out_f32_t spwm;          /**< A/B 双桥臂归一化占空比（停机或故障归 0）。 */
    dpc_f32_t              mod;           /**< 归一化调制比 [-1, 1]。 */
    dpc_f32_t              v_ref;         /**< 离网瞬时电压参考 [V]。 */
    dpc_f32_t              i_ref;         /**< 瞬时电流参考 [A]。 */
    dpc_f32_t              theta;         /**< 当前正弦相位或 PLL 估计相位 [rad]。 */
    uint32_t               locked;        /**< 并网模式下 PLL 连续锁定标志（离网恒为 1）。 */
    uint32_t               pwm_enable;    /**< 请求 BSP 使能 PWM（1）或封波（0）。 */
    uint32_t               faults;        /**< 锁存故障位掩码。 */
} dpc_inv_1ph_out_f32_t;

/** 单相逆变器运行实例（单写者，零动态分配）。 */
typedef struct
{
    dpc_pr_f32_t        v_pr;             /**< 电压外环 PR。 */
    dpc_pr_f32_t        i_pr;             /**< 电流内环 PR。 */
    dpc_sogi_pll_f32_t  pll;              /**< 单相 SOGI-PLL。 */
    dpc_sinegen_f32_t   sinegen;          /**< 离网单位正弦参考发生器。 */
    dpc_softstart_f32_t v_start;          /**< 离网电压幅值软启动。 */
    dpc_fault_t         fault;            /**< 故障锁存。 */
    dpc_f32_t           bus_min;          /**< 母线欠压门限 [V]。 */
    dpc_f32_t           bus_trip;         /**< 母线过压门限 [V]。 */
    dpc_f32_t           vac_trip;         /**< 交流过压门限 [V]。 */
    dpc_f32_t           i_trip;           /**< 电感过流门限 [A]。 */
    dpc_f32_t           i_limit;          /**< 电流参考限幅 [A]。 */
    dpc_f32_t           guard;            /**< SPWM 最小占空比留边。 */
    dpc_f32_t           lock_tol;         /**< PLL 锁定 q 误差上限。 */
    uint32_t            mode;             /**< 离网/并网模式。 */
    uint32_t            lock_samples;     /**< 连续锁定需求拍数。 */
    uint32_t            lock_cnt;         /**< 当前连续锁定计数。 */
    uint32_t            ready;            /**< 初始化就绪。 */
    uint32_t            armed;            /**< 上拍使能状态。 */
    uint16_t            spwm_mode;        /**< SPWM 双极性/单极性模式。 */
    uint16_t            reserved;         /**< 对齐填充。 */
} dpc_inv_1ph_f32_t;

/** @brief 初始化单相离网/并网逆变器；失败清零实例。 */
dpc_status_t dpc_inv_1ph_init_f32(dpc_inv_1ph_f32_t *inv, const dpc_inv_1ph_cfg_f32_t *cfg);

/** @brief 快环单拍执行单相逆变控制、SPWM 调制与故障锁存。
 *  @note 并网防孤岛检测、交流继电器时序、隔离与硬件快断保护必须由 BSP/硬件独立实现。
 */
void dpc_inv_1ph_fast_step_f32(dpc_inv_1ph_f32_t *inv, const dpc_inv_1ph_in_f32_t *in, dpc_inv_1ph_out_f32_t *out);

/** @brief 停机确认后清除故障锁存。 */
dpc_status_t dpc_inv_1ph_clear_f32(dpc_inv_1ph_f32_t *inv);

#ifdef __cplusplus
}
#endif
#endif
