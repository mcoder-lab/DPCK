/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_dab_eps_f32.c
 *  @brief 双有源桥（DAB）扩展移相（EPS）四桥臂调制实现（复用 DAB SPS 闭环与保护）。
 *  @details
 *    在 SPS 外移相 d2 基础上叠加原边内移相 d1，降低轻载与宽电压变比下的回流功率，
 *    提升全桥软开关（ZVS）覆盖范围；故障与停机闭锁完全继承内部 dpc_dab_sps_f32_t。
 */
#include "L3/app/power/dcdc/dpc_dab_eps_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

/** @brief 初始化双有源桥扩展移相（DAB EPS）控制器（内移相 + 内部 SPS 外环）。
 *  @details 校验原边内移相 inner ∈ [0, 0.2] 且 inner + phase_limit <= 0.45，再初始化内嵌 SPS 实例。
 *  @param[out] eps DAB EPS 实例指针（不可为 NULL）。
 *  @param[in]  cfg 配置结构体（含内嵌 SPS 配置与原边内移相角 inner）。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针或非有限值；DPC_ERR_RANGE 移相或 SPS 参数越界。
 *  @note 初始化阶段调用，失败自动清零实例。
 */
dpc_status_t dpc_dab_eps_init_f32(dpc_dab_eps_f32_t *eps, const dpc_dab_eps_cfg_f32_t *cfg)
{
    if (eps == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_dab_eps_f32_t empty = {0};
    *eps                                 = empty;
    if ((cfg == NULL) || !dpc_isfinite_f32(cfg->inner))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->inner < 0.0f) || (cfg->inner > 0.2f) || (cfg->inner + cfg->voltage.phase_limit > 0.45f))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_status_t status = dpc_dab_sps_init_f32(&eps->sps, &cfg->voltage);
    if (status != DPC_OK)
    {
        *eps = empty;
        return status;
    }
    eps->inner = cfg->inner;
    eps->ready = 1u;
    return DPC_OK;
}

/** @brief DAB EPS 快环单拍执行（委托 SPS 闭环与保护，再映射四桥臂内外移相）。
 *  @details 仅当内嵌 SPS 许可 pwm_enable==1 时调用 dpc_phase_shift_eps_run_f32 生成四桥臂相位。
 *  @param[in,out] eps 已初始化的 DAB EPS 实例（单写者）。
 *  @param[in]     in  与 SPS 共用的原副边电压、电流、给定及互锁输入。
 *  @param[out]    out 完全覆写的四桥臂内外移相命令、软启参考、PWM 许可与故障位。
 *  @note 快环 ISR 调用。
 */
void dpc_dab_eps_fast_step_f32(dpc_dab_eps_f32_t *eps, const dpc_dab_sps_in_f32_t *in, dpc_dab_eps_out_f32_t *out)
{
    if (out == NULL)
    {
        return;
    }
    static const dpc_dab_eps_out_f32_t off = {0};
    *out                                   = off;
    if ((eps == NULL) || (eps->ready == 0u))
    {
        out->faults = DPC_FAULT_INPUT;
        return;
    }
    dpc_dab_sps_out_f32_t sps;
    dpc_dab_sps_fast_step_f32(&eps->sps, in, &sps);
    out->faults = sps.faults;
    if (sps.pwm_enable == 1u)
    {
        dpc_phase_shift_eps_run_f32(sps.phase.shift, eps->inner, &out->bridge);
        out->ramp_ref   = sps.ramp_ref;
        out->pwm_enable = 1u;
    }
}

/** @brief 停机确认后清除 DAB EPS（及其内嵌 SPS）故障锁存与状态。
 *  @param[in,out] eps 已初始化的 DAB EPS 实例。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_STATE 未初始化或未确认停机。
 *  @note 须先观测 enable==0 后再调用。
 */
dpc_status_t dpc_dab_eps_clear_f32(dpc_dab_eps_f32_t *eps)
{
    if (eps == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if (eps->ready == 0u)
    {
        return DPC_ERR_STATE;
    }
    return dpc_dab_sps_clear_f32(&eps->sps);
}
