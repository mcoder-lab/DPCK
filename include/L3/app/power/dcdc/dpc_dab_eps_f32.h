/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_dab_eps_f32.h
 *  @brief DAB EPS 控制器：沿用已校验的 SPS 安全电压环，增加桥臂内移相。
 */
#ifndef DPC_DAB_EPS_F32_H
#define DPC_DAB_EPS_F32_H
#include "L3/app/power/dcdc/dpc_dab_sps_f32.h"
#include "L2/pe/modulation/dpc_phase_shift_eps_f32.h"
#ifdef __cplusplus
extern "C" {
#endif

/** EPS 只在二次桥实施对称内移相，初始外移相来自 SPS 电压 PI。 */
typedef struct
{
    dpc_dab_sps_cfg_f32_t voltage;            /**< 电压 PI、硬件联锁及软件保护参数。 */
    dpc_f32_t             inner;              /**< 内移相 [0,0.2] 周期；0 时严格退化成 SPS。 */
} dpc_dab_eps_cfg_f32_t;

/** EPS 输出四桥臂周期起点，由 BSP 做原子同步提交。 */
typedef struct
{
    dpc_phase_shift_eps_out_f32_t bridge;     /**< 二次桥三电平激励。 */
    dpc_f32_t                     ramp_ref;   /**< 软启动参考 [V]。 */
    uint32_t                      pwm_enable; /**< 许可请求，硬件保护必须独立。 */
    uint32_t                      faults;     /**< 已锁存软件故障。 */
} dpc_dab_eps_out_f32_t;

/** EPS 独占状态。 */
typedef struct
{
    dpc_dab_sps_f32_t sps;                    /**< 两桥共用软件保护、电压 PI 及软启动。 */
    dpc_f32_t         inner;                  /**< 内移相 [周期]。 */
    uint32_t          ready;                  /**< 初始化有效标志。 */
} dpc_dab_eps_f32_t;

/** @brief 配置 EPS 二次桥内移相与底层 SPS 安全约束。 */
dpc_status_t dpc_dab_eps_init_f32(dpc_dab_eps_f32_t *eps, const dpc_dab_eps_cfg_f32_t *cfg);

/** @brief 每拍输出四桥臂逻辑相位，故障时所有许可和相位清零。 */
void dpc_dab_eps_fast_step_f32(dpc_dab_eps_f32_t *eps, const dpc_dab_sps_in_f32_t *in, dpc_dab_eps_out_f32_t *out);

/** @brief 外部停机并确认硬件安全后清除故障。 */
dpc_status_t dpc_dab_eps_clear_f32(dpc_dab_eps_f32_t *eps);
#ifdef __cplusplus
}
#endif
#endif
