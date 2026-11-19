/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_dab_sps_f32.h
 *  @brief 双有源桥 DAB SPS 电压闭环：PI、软启动与故障互锁。
 */
#ifndef DPC_DAB_SPS_F32_H
#define DPC_DAB_SPS_F32_H
#include "L2/ctrl/controller/dpc_pi_f32.h"
#include "L2/ctrl/ref/dpc_softstart_f32.h"
#include "L2/pe/modulation/dpc_phase_shift_f32.h"
#include "L2/pe/protect/dpc_fault.h"
#ifdef __cplusplus
extern "C" {
#endif

/** DAB 软件电压环配置；一次侧领先为正向功率，反向能量用负移相。 */
typedef struct
{
    dpc_pi_cfg_f32_t voltage;             /**< PI 输出单位为开关周期移相 [-]。 */
    dpc_f32_t        ts;                  /**< 控制周期 [s]，范围 [1e-6,0.01]。 */
    dpc_f32_t        slew;                /**< 二次侧参考斜坡 [V/s]，正且 ≤ 1e6。 */
    dpc_f32_t        primary_min;         /**< 一次侧最低电压 [V]，≥ 1e-3。 */
    dpc_f32_t        primary_max;         /**< 一次侧最高电压 [V]，≤ 1e6。 */
    dpc_f32_t        secondary_min;       /**< 二次侧最低安全测量电压 [V]，≥ 1e-3。 */
    dpc_f32_t        secondary_trip;      /**< 二次侧过压保护电压 [V]，≤ 1e6。 */
    dpc_f32_t        current_trip;        /**< 交流电感电流绝对保护阈值 [A]。 */
    dpc_f32_t        phase_limit;         /**< 最大移相绝对值 (0,0.25] 周期。 */
} dpc_dab_sps_cfg_f32_t;

/** 同拍采样；门极驱动就绪应由独立安全联锁确认。 */
typedef struct
{
    dpc_f32_t primary;                    /**< 一次侧母线电压 [V]。 */
    dpc_f32_t secondary;                  /**< 二次侧母线电压 [V]。 */
    dpc_f32_t current;                    /**< 变压器漏感/桥臂电流采样 [A]。 */
    dpc_f32_t reference;                  /**< 二次侧电压命令 [V]。 */
    uint32_t  sample_valid;               /**< 同拍采样和隔离传感链有效为 1。 */
    uint32_t  interlock_ok;               /**< 独立硬件联锁确认就绪为 1。 */
    uint32_t  enable;                     /**< 使能请求 0 或 1。 */
} dpc_dab_sps_in_f32_t;

/** PWM 请求；真实四桥臂互补驱动、死区与先停后开均属于 BSP。 */
typedef struct
{
    dpc_phase_shift_out_f32_t phase;      /**< 两个 50% 桥式方波的相位。 */
    dpc_f32_t                 ramp_ref;   /**< 软启动后的二次侧参考 [V]。 */
    uint32_t                  pwm_enable; /**< 仅为 PWM 许可请求。 */
    uint32_t                  faults;     /**< 已锁存的软件故障。 */
} dpc_dab_sps_out_f32_t;

/** DAB PI、参考斜坡与软件故障状态，实例只允许一位写者。 */
typedef struct
{
    dpc_pi_f32_t        voltage;          /**< 双向电压误差 PI。 */
    dpc_softstart_f32_t start;            /**< 电压参考限速。 */
    dpc_fault_t         fault;            /**< 软件故障锁存。 */
    dpc_f32_t           primary_min;      /**< 输入下限。 */
    dpc_f32_t           primary_max;      /**< 输入上限。 */
    dpc_f32_t           secondary_min;    /**< 输出下限。 */
    dpc_f32_t           secondary_trip;   /**< 输出过压。 */
    dpc_f32_t           current_trip;     /**< 电流绝对保护阈值。 */
    dpc_f32_t           phase_limit;      /**< 移相绝对限制。 */
    uint32_t            ready;            /**< 初始化成功。 */
    uint32_t            armed;            /**< 上一拍已启用。 */
} dpc_dab_sps_f32_t;

/** @brief 初始化 DAB SPS 双向电压 PI、软启动与限幅；失败时清零。 */
dpc_status_t dpc_dab_sps_init_f32(dpc_dab_sps_f32_t *dab, const dpc_dab_sps_cfg_f32_t *cfg);

/** @brief 每拍执行保护、参考斜坡与双桥移相。
 *  @param[in,out] dab 独占实例。
 *  @param[in] in 同拍实际电压与漏感电流及硬件联锁状态。
 *  @param[out] out 完全覆盖的桥式 PWM 许可与移相命令。
 *  @note 本函数不能替代变压器伏秒平衡、磁通/饱和、直通或硬件比较器保护。
 */
void dpc_dab_sps_fast_step_f32(dpc_dab_sps_f32_t *dab, const dpc_dab_sps_in_f32_t *in, dpc_dab_sps_out_f32_t *out);

/** @brief 停机确认后由 BSP 判断硬件恢复条件并清故障。 */
dpc_status_t dpc_dab_sps_clear_f32(dpc_dab_sps_f32_t *dab);

#ifdef __cplusplus
}
#endif
#endif
