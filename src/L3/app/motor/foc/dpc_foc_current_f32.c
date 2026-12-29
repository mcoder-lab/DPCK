/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_foc_current_f32.c
 *  @brief 编码器 FOC 的共享 CPU／CLA 电流环内核。
 */
#include "L3/app/motor/foc/dpc_foc_current_f32.h"
#include "L0/core/dpc_finite.h"

/* 内部辅助：校核 d/q 电流环 PI 增益上界、采样周期及双向对称电压输出范围。 */
static uint16_t dpc_priv_foc_pi_range(const dpc_pi_cfg_f32_t *cfg)
{
    return (uint16_t)((cfg->kp <= 1.0e6f) && (cfg->ki <= 1.0e6f) && (cfg->ts >= 1.0e-6f) && (cfg->ts <= 1.0f) &&
                      (cfg->out_min >= -1.0e6f) && (cfg->out_min < 0.0f) && (cfg->out_max > 0.0f) &&
                      (cfg->out_max <= 1.0e6f));
}

/** @brief 初始化共享 FOC d/q 电流环内核（含解耦参数、死区补偿与 SVPWM 电压圆系数）。
 *  @details 预计算电压圆最大线性调制半径比 radius_ratio = (1/sqrt(3))*(1 - 2*(guard + dead_amt))，
 *           使快环内联函数 dpc_foc_current_run_f32() 可直接部署于 CPU 与 TI CLA1。
 *  @param[out] loop FOC 电流环实例指针（不可为 NULL）。
 *  @param[in]  cfg  配置结构体（含 d/q 轴 PI、Ld/Lq/ψf、占空比留边与死区补偿参数）。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针或非有限值；DPC_ERR_RANGE 参数越界。
 *  @note 初始化阶段调用，失败自动清零实例。
 */
dpc_status_t dpc_foc_current_init_f32(dpc_foc_current_f32_t *loop, const dpc_foc_current_cfg_f32_t *cfg)
{
    if (loop == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_foc_current_f32_t empty = {0};
    *loop                             = empty;
    if ((cfg == NULL) || !dpc_isfinite_f32(cfg->ld) || !dpc_isfinite_f32(cfg->lq) || !dpc_isfinite_f32(cfg->flux) ||
        !dpc_isfinite_f32(cfg->duty_guard))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->ld < 0.0f) || (cfg->ld > 1.0f) || (cfg->lq < 0.0f) || (cfg->lq > 1.0f) || (cfg->flux < 0.0f) ||
        (cfg->flux > 1.0f) || (cfg->duty_guard < 0.0f) || (cfg->duty_guard > 0.2f))
    {
        return DPC_ERR_RANGE;
    }
    if ((dpc_pi_init_f32(&loop->d, &cfg->d) != DPC_OK) || (dpc_pi_init_f32(&loop->q, &cfg->q) != DPC_OK) ||
        (dpc_deadtime_comp_init_f32(&loop->deadtime, cfg->dead_fraction, cfg->dead_band) != DPC_OK) ||
        !dpc_priv_foc_pi_range(&cfg->d) || !dpc_priv_foc_pi_range(&cfg->q) || (cfg->d.ts < cfg->q.ts) ||
        (cfg->d.ts > cfg->q.ts))
    {
        *loop = empty;
        return DPC_ERR_RANGE;
    }
    loop->ld    = cfg->ld;
    loop->lq    = cfg->lq;
    loop->flux  = cfg->flux;
    loop->guard = cfg->duty_guard;
    /* 死区修正前可用跨度扣除两端保护区和单边补偿。 */
    loop->radius_ratio = DPC_M_INV_SQRT3_F32 * (1.0f - 2.0f * (loop->guard + loop->deadtime.amount));
    return DPC_OK;
}
