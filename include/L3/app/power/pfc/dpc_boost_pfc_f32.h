/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_boost_pfc_f32.h
 *  @brief 单相桥式 Boost PFC，平均电流内环与母线电压外环。
 */
#ifndef DPC_BOOST_PFC_F32_H
#define DPC_BOOST_PFC_F32_H

#include "L2/ctrl/observer/dpc_sogi_pll_f32.h"
#include "L2/pe/measure/dpc_power_f32.h"
#include "L2/ctrl/ref/dpc_softstart_f32.h"
#include "L2/pe/protect/dpc_fault.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 带整流桥的单相 Boost 配置。不得用于图腾柱 PFC。 */
typedef struct
{
    dpc_sogi_pll_cfg_f32_t grid;         /**< 电网 SOGI-PLL，采样周期等于 ts。 */
    dpc_pi_cfg_f32_t       voltage;      /**< 慢速母线 PI，输出电流峰值 [A]，下限为零。 */
    dpc_pi_cfg_f32_t       current;      /**< 快速电流 PI，输出占空比修正量 [-]。 */
    dpc_f32_t              ts;           /**< PWM 采样周期 [s]，范围 [1e-6,1e-3]。 */
    dpc_f32_t              ac_peak;      /**< 输入电压标称峰值 [V]，用于电流波形归一化。 */
    dpc_f32_t              ac_limit;     /**< 交流峰值硬限幅 [V]，范围 (ac_peak,1000]。 */
    dpc_f32_t              bus_min;      /**< 直流母线下限 [V]。 */
    dpc_f32_t              bus_trip;     /**< 直流母线过压阈值 [V]。 */
    dpc_f32_t              current_trip; /**< 电感电流硬限幅 [A]，正且 ≤ 100。 */
    dpc_f32_t              duty_max;     /**< 允许 PWM 占空比上界 [-]，范围 (0,0.97]。 */
    dpc_f32_t              zero_band;    /**< 整流输入接近过零的 PWM 禁止带 [V]。 */
    dpc_f32_t              slew;         /**< 直流母线参考软启动斜率 [V/s]。 */
    uint32_t               voltage_div;  /**< 电压环分频周期 [1,1000]。 */
} dpc_boost_pfc_cfg_f32_t;

/** 同拍 ADC 数据、BSP 同步许可和设定值。 */
typedef struct
{
    dpc_f32_t vac;                       /**< 实际交流电压 [V]，带正负号。 */
    dpc_f32_t vbus;                      /**< 实际直流母线电压 [V]。 */
    dpc_f32_t il;                        /**< 整流后电感电流 [A]，非负。 */
    dpc_f32_t vbus_ref;                  /**< 母线设定 [V]，必须处于 (bus_min,bus_trip)。 */
    uint32_t  sample_valid;              /**< ADC 与时序有效才为 1。 */
    uint32_t  grid_valid;                /**< BSP 独立确认频率、幅值、PLL 锁定才为 1。 */
    uint32_t  enable;                    /**< 应用请求运行仅 0/1。 */
} dpc_boost_pfc_in_f32_t;

/** 输出给独立硬件 BSP，不直接写 PWM/保护寄存器。 */
typedef struct
{
    dpc_f32_t duty;                      /**< Boost 开关归一化占空比 [-]。 */
    dpc_f32_t current_ref;               /**< 电感电流目标 [A]，过零时为零。 */
    dpc_f32_t ramp_ref;                  /**< 当前软启动直流母线参考 [V]。 */
    dpc_f32_t theta;                     /**< 监控用的 SOGI-PLL 相位 [rad]。 */
    uint32_t  pwm_enable;                /**< 请求 PWM 启动为 1，否则必须硬件关断。 */
    uint32_t  faults;                    /**< 粘滞故障位。 */
} dpc_boost_pfc_out_f32_t;

/** 所有状态只允许同一个执行上下文顺序调用。 */
typedef struct
{
    dpc_sogi_pll_f32_t  grid;            /**< 电网估计器，仅做诊断，不构成运行许可。 */
    dpc_power_f32_t     power;           /**< 单相电网功率估计，供后台查看。 */
    dpc_pi_f32_t        voltage;         /**< 母线慢速 PI。 */
    dpc_pi_f32_t        current;         /**< 电流快速 PI。 */
    dpc_softstart_f32_t start;           /**< 母线参考软启动。 */
    dpc_fault_t         fault;           /**< 故障锁存。 */
    dpc_f32_t           inv_ac_peak;     /**< 标称交流峰值的倒数 [1/V]，初始化时计算。 */
    dpc_f32_t           ac_limit;        /**< 电网输入幅值硬限幅 [V]。 */
    dpc_f32_t           bus_min;         /**< 最小母线 [V]。 */
    dpc_f32_t           bus_trip;        /**< 最大母线 [V]。 */
    dpc_f32_t           current_trip;    /**< 最大电感电流 [A]。 */
    dpc_f32_t           duty_max;        /**< PWM 最大允许占空比。 */
    dpc_f32_t           zero_band;       /**< 电压过零禁止带。 */
    dpc_f32_t           current_peak;    /**< 外环输出的电流峰值参考 [A]。 */
    uint32_t            voltage_div;     /**< 外环调度分频。 */
    uint32_t            counter;         /**< 外环分频计数。 */
    uint32_t            ready;           /**< 初始化成功标志。 */
    uint32_t            armed;           /**< 最近一次有效运行请求。 */
} dpc_boost_pfc_f32_t;

/** @brief 在 CPU 上初始化 PFC 并验证全部安全边界。
 *  @param[out] pfc 实例，失败时清零且不可使能 PWM。
 *  @param[in] cfg 有界电源参数、双 PI、SOGI-PLL。
 *  @return 状态码。
 */
dpc_status_t dpc_boost_pfc_init_f32(dpc_boost_pfc_f32_t *pfc, const dpc_boost_pfc_cfg_f32_t *cfg);

/** @brief 单拍快速控制：输入校验、PLL、慢/快 PI、前馈、软件锁存。
 *  @param[in,out] pfc 独占且初始化成功的实例。
 *  @param[in] in 同拍合法 ADC、已验证外部同步许可及运行命令。
 *  @param[out] out 完全覆盖的 PWM 请求。
 *  @note 运行入口只计算占空比；外部硬件关断和门极互锁必须由 BSP 完成。
 */
void dpc_boost_pfc_fast_step_f32(dpc_boost_pfc_f32_t *pfc, const dpc_boost_pfc_in_f32_t *in,
                                 dpc_boost_pfc_out_f32_t *out);

/** @brief 快环已经观察停止命令且 BSP 确认可恢复时才清故障。
 *  @param[in,out] pfc 独占实例。
 *  @return 状态码；运行中返回 DPC_ERR_STATE。
 */
dpc_status_t dpc_boost_pfc_clear_f32(dpc_boost_pfc_f32_t *pfc);

#ifdef __cplusplus
}
#endif
#endif
