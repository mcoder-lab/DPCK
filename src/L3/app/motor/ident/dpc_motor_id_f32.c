/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_motor_id_f32.c
 *  @brief 分阶段线性最小二乘 PMSM Rs/Ld/Lq/ψf 辨识与电流 PI 自整定实现。
 *  @details
 *    辨识顺序（强依赖门控 RS -> LD/LQ -> FLUX）：
 *      1. RS  ：静止稳态直流注入（|di/dt| <= min_di, vd > 0），回归 Rs = Σ(id*vd)/Σ(id^2)；
 *      2. LD/LQ：静止斜坡/阶跃激励，采用尺度归一化回归 L = Σ[(v-Rs*i)*Ts]*Δi / Σ(Δi^2)，
 *               配合 Kahan 补偿求和彻底消除百万样本 f32 精度漂移与 1/Ts^2 溢出；
 *      3. FLUX：匀速旋转反电势方程回归 ψf = Σ[ω*(vq - Rs*iq - Lq*diq/dt - ω*Ld*id)] / Σ(ω^2)；
 *      4. 自整定：按零极点对消 Kp = L*2π*fc、Ki = Rs*2π*fc 生成共享 FOC 电流环参数。
 */
#include "L3/app/motor/ident/dpc_motor_id_f32.h"
#include "L0/core/dpc_finite.h"
#include <stddef.h>

/** @brief 初始化 PMSM 离线参数辨识器（配置激励门槛、物理上限与最小有效样本数）。
 *  @details 预计算 1/Ts 供微分与回归使用；失败时自动清零实例。
 *  @param[out] id  参数辨识实例指针（不可为 NULL）。
 *  @param[in]  cfg 配置结构体（含激励电流/变化率/转速门槛、安全限幅及参数上限）。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针或非有限值；DPC_ERR_RANGE 参数越界。
 *  @note 初始化阶段调用；辨识顺序须遵循 RS -> LD/LQ -> FLUX。
 */
dpc_status_t dpc_motor_id_init_f32(dpc_motor_id_f32_t *id, const dpc_motor_id_cfg_f32_t *cfg)
{
    if (id == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_motor_id_f32_t empty = {0};
    *id                                   = empty;
    if ((cfg == NULL) || !dpc_isfinite_f32(cfg->ts) || !dpc_isfinite_f32(cfg->min_current) ||
        !dpc_isfinite_f32(cfg->min_di) || !dpc_isfinite_f32(cfg->min_omega) || !dpc_isfinite_f32(cfg->current_limit) ||
        !dpc_isfinite_f32(cfg->voltage_limit) || !dpc_isfinite_f32(cfg->rs_max) ||
        !dpc_isfinite_f32(cfg->inductance_max) || !dpc_isfinite_f32(cfg->flux_max))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->ts < 1.0e-6f) || (cfg->ts > 0.01f) || (cfg->min_current <= 0.0f) ||
        (cfg->min_current >= cfg->current_limit) || (cfg->min_di <= 0.0f) || (cfg->min_di > 1.0e6f) ||
        (cfg->min_omega < 1.0f) || (cfg->min_omega > 1.0e4f) || (cfg->current_limit > 100.0f) ||
        (cfg->voltage_limit < 1.0f) || (cfg->voltage_limit > 1000.0f) || (cfg->rs_max <= 0.0f) ||
        (cfg->rs_max > 100.0f) || (cfg->inductance_max <= 0.0f) || (cfg->inductance_max > 1.0f) ||
        (cfg->flux_max <= 0.0f) || (cfg->flux_max > 10.0f) || (cfg->min_samples < 8u) || (cfg->min_samples > 4096u))
    {
        return DPC_ERR_RANGE;
    }
    id->ts             = cfg->ts;
    id->inv_ts         = 1.0f / cfg->ts;
    id->min_current    = cfg->min_current;
    id->min_di         = cfg->min_di;
    id->min_omega      = cfg->min_omega;
    id->current_limit  = cfg->current_limit;
    id->voltage_limit  = cfg->voltage_limit;
    id->rs_max         = cfg->rs_max;
    id->inductance_max = cfg->inductance_max;
    id->flux_max       = cfg->flux_max;
    id->min_samples    = cfg->min_samples;
    id->ready          = 1u;
    return DPC_OK;
}

/** @brief 开启指定参数辨识阶段并校验前置依赖（LD/LQ 需先完成 RS，FLUX 需先完成 RS+LD+LQ）。
 *  @details 清零 Kahan 回归累加器与样本计数，并撤销本阶段及所有后续依赖阶段的有效标志。
 *  @param[in,out] id    已初始化的辨识实例。
 *  @param[in]     stage 目标阶段掩码（DPC_MOTOR_ID_RS / LD / LQ / FLUX）。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 非法阶段码；DPC_ERR_STATE 未初始化或前置阶段未完成。
 *  @note 每阶段采样前调用一次。
 */
dpc_status_t dpc_motor_id_begin_f32(dpc_motor_id_f32_t *id, uint32_t stage)
{
    if ((id == NULL) || (id->ready == 0u))
    {
        return DPC_ERR_STATE;
    }
    if ((stage != DPC_MOTOR_ID_RS) && (stage != DPC_MOTOR_ID_LD) && (stage != DPC_MOTOR_ID_LQ) &&
        (stage != DPC_MOTOR_ID_FLUX))
    {
        return DPC_ERR_PARAM;
    }
    if (((stage == DPC_MOTOR_ID_LD) || (stage == DPC_MOTOR_ID_LQ)) && ((id->result.valid_mask & DPC_MOTOR_ID_RS) == 0u))
    {
        return DPC_ERR_STATE;
    }
    if ((stage == DPC_MOTOR_ID_FLUX) &&
        ((id->result.valid_mask & (DPC_MOTOR_ID_RS | DPC_MOTOR_ID_LD | DPC_MOTOR_ID_LQ)) !=
         (DPC_MOTOR_ID_RS | DPC_MOTOR_ID_LD | DPC_MOTOR_ID_LQ)))
    {
        return DPC_ERR_STATE;
    }
    id->stage   = stage;
    id->sum_xy  = 0.0f;
    id->comp_xy = 0.0f;
    id->sum_xx  = 0.0f;
    id->comp_xx = 0.0f;
    id->samples = 0u;
    id->primed  = 0u;
    /* 重测前撤销本阶段及所有依赖后续阶段的有效资格。 */
    if (stage == DPC_MOTOR_ID_RS)
    {
        id->result.valid_mask = 0u;
    }
    else if ((stage == DPC_MOTOR_ID_LD) || (stage == DPC_MOTOR_ID_LQ))
    {
        id->result.valid_mask &= ~DPC_MOTOR_ID_FLUX;
        id->result.valid_mask &= ~stage;
    }
    else
    {
        id->result.valid_mask &= ~DPC_MOTOR_ID_FLUX;
    }
    return DPC_OK;
}

/** @brief 喂入单拍 dq 电压/电流/电角速度激励样本并执行 Kahan 最小二乘累加。
 *  @details 按当前 stage 校验静止稳态/动态斜率/匀速转速门槛；LD/LQ 采用尺度归一化防 f32 溢出。
 *  @param[in,out] id     已进入辨识阶段的实例。
 *  @param[in]     sample 本拍同拍采样的 (vd, vq, id, iq, omega, valid)。
 *  @return DPC_OK 计入样本；DPC_ERR_PARAM/RANGE 采样非法；DPC_ERR_STATE 未达激励门槛；DPC_ERR_NUMERIC 溢出。
 *  @note 在辨识激励期间每拍调用；首拍仅建基返回 DPC_ERR_STATE 属正常现象。
 */
dpc_status_t dpc_motor_id_sample_f32(dpc_motor_id_f32_t *id, const dpc_motor_id_sample_f32_t *sample)
{
    if ((id == NULL) || (id->ready == 0u) || (id->stage == 0u))
    {
        return DPC_ERR_STATE;
    }
    if ((sample == NULL) || (sample->valid != 1u) || !dpc_isfinite_f32(sample->vd) || !dpc_isfinite_f32(sample->vq) ||
        !dpc_isfinite_f32(sample->id) || !dpc_isfinite_f32(sample->iq) || !dpc_isfinite_f32(sample->omega))
    {
        id->primed = 0u;
        return DPC_ERR_PARAM;
    }
    if ((sample->vd > id->voltage_limit) || (sample->vd < -id->voltage_limit) || (sample->vq > id->voltage_limit) ||
        (sample->vq < -id->voltage_limit) || (sample->id > id->current_limit) || (sample->id < -id->current_limit) ||
        (sample->iq > id->current_limit) || (sample->iq < -id->current_limit) || (sample->omega > 1.0e4f) ||
        (sample->omega < -1.0e4f))
    {
        id->primed = 0u;
        return DPC_ERR_RANGE;
    }
    const dpc_f32_t previous_d = id->prev_id;
    const dpc_f32_t previous_q = id->prev_iq;
    id->prev_id                = sample->id;
    id->prev_iq                = sample->iq;
    const uint32_t was_primed  = id->primed;
    id->primed                 = 1u;
    dpc_f32_t x                = 0.0f;
    dpc_f32_t y                = 0.0f;
    dpc_f32_t di_rate          = 0.0f;
    if (id->stage == DPC_MOTOR_ID_RS)
    {
        if ((sample->omega <= -id->min_omega) || (sample->omega >= id->min_omega) || (sample->id < id->min_current) ||
            (sample->vd <= 0.0f) || (sample->iq > id->min_current) || (sample->iq < -id->min_current))
        {
            return DPC_ERR_STATE;
        }
        /* Rs 的电压方程只在电流稳态成立；未收敛的阶跃含 L·di/dt。
         * 只允许已建立前次采样且 d 轴变化速率低于门限的 DC 平台。
         */
        const dpc_f32_t did = (sample->id - previous_d) * id->inv_ts;
        if ((was_primed == 0u) || (did > id->min_di) || (did < -id->min_di))
        {
            return DPC_ERR_STATE;
        }
        x = sample->id;
        y = sample->vd;
    }
    else if (id->stage == DPC_MOTOR_ID_LD)
    {
        /* LD 尺度归一化回归：L = Σ[(vd - Rs*id)*Ts]*di / Σ(di^2)，避免 1/Ts^2 造成 f32 平方累加溢出。 */
        const dpc_f32_t di = sample->id - previous_d;
        di_rate            = di * id->inv_ts;
        x                  = di;
        y                  = (sample->vd - id->result.rs * sample->id) * id->ts;
    }
    else if (id->stage == DPC_MOTOR_ID_LQ)
    {
        /* LQ 尺度归一化回归：L = Σ[(vq - Rs*iq)*Ts]*dq / Σ(dq^2)。 */
        const dpc_f32_t dq = sample->iq - previous_q;
        di_rate            = dq * id->inv_ts;
        x                  = dq;
        y                  = (sample->vq - id->result.rs * sample->iq) * id->ts;
    }
    else
    {
        x = sample->omega;
        y = sample->vq - id->result.rs * sample->iq - id->result.lq * (sample->iq - previous_q) * id->inv_ts -
            sample->omega * id->result.ld * sample->id;
    }
    if ((id->stage != DPC_MOTOR_ID_RS) && (was_primed == 0u))
    {
        return DPC_ERR_STATE;
    }
    if (((id->stage == DPC_MOTOR_ID_LD) || (id->stage == DPC_MOTOR_ID_LQ)) &&
        ((sample->omega <= -id->min_omega) || (sample->omega >= id->min_omega) ||
         ((di_rate < id->min_di) && (di_rate > -id->min_di))))
    {
        return DPC_ERR_STATE;
    }
    if ((id->stage == DPC_MOTOR_ID_FLUX) && ((x < id->min_omega) && (x > -id->min_omega)))
    {
        return DPC_ERR_STATE;
    }
    if (id->samples >= 1000000u)
    {
        return DPC_ERR_STATE;
    }
    /* Kahan 补偿求和：在不引入 Cortex-M4F/C28x 软件 double 库开销的前提下消除百万级样本舍入漂移。 */
    {
        const dpc_f32_t term_xy = (x * y) - id->comp_xy;
        const dpc_f32_t next_xy = id->sum_xy + term_xy;
        id->comp_xy             = (next_xy - id->sum_xy) - term_xy;
        id->sum_xy              = next_xy;

        const dpc_f32_t term_xx = (x * x) - id->comp_xx;
        const dpc_f32_t next_xx = id->sum_xx + term_xx;
        id->comp_xx             = (next_xx - id->sum_xx) - term_xx;
        id->sum_xx              = next_xx;
    }
    ++id->samples;
    if (!dpc_isfinite_f32(id->sum_xy) || !dpc_isfinite_f32(id->sum_xx) || (id->samples > 1000000u))
    {
        return DPC_ERR_NUMERIC;
    }
    return DPC_OK;
}

/** @brief 结算当前辨识阶段最小二乘估计值（sum_xy / sum_xx）并校验物理合理上限。
 *  @details 成功后写入 result 对应字段、置位 valid_mask 并清零 stage。
 *  @param[in,out] id 样本数已达 min_samples 的辨识实例。
 *  @return DPC_OK 成功；DPC_ERR_STATE 未启动或样本不足；DPC_ERR_RANGE 估计值超物理边界。
 *  @note 每阶段采样完成后由上层辨识状态机调用。
 */
dpc_status_t dpc_motor_id_finish_f32(dpc_motor_id_f32_t *id)
{
    if ((id == NULL) || (id->ready == 0u) || (id->stage == 0u) || (id->samples < id->min_samples) ||
        (id->sum_xx <= 0.0f))
    {
        return DPC_ERR_STATE;
    }
    const dpc_f32_t estimate = id->sum_xy / id->sum_xx;
    dpc_f32_t       upper    = id->rs_max;
    if ((id->stage == DPC_MOTOR_ID_LD) || (id->stage == DPC_MOTOR_ID_LQ))
    {
        upper = id->inductance_max;
    }
    else if (id->stage == DPC_MOTOR_ID_FLUX)
    {
        upper = id->flux_max;
    }
    if (!dpc_isfinite_f32(estimate) || (estimate <= 0.0f) || (estimate > upper))
    {
        return DPC_ERR_RANGE;
    }
    if (id->stage == DPC_MOTOR_ID_RS)
    {
        id->result.rs = estimate;
    }
    else if (id->stage == DPC_MOTOR_ID_LD)
    {
        id->result.ld = estimate;
    }
    else if (id->stage == DPC_MOTOR_ID_LQ)
    {
        id->result.lq = estimate;
    }
    else
    {
        id->result.flux = estimate;
    }
    id->result.valid_mask |= id->stage;
    id->stage = 0u;
    return DPC_OK;
}

/** @brief 根据完整辨识结果按零极点对消法自动综合 d/q 轴电流环 PI 配置。
 *  @details 计算公式：Kp_d = Ld*ωc, Kp_q = Lq*ωc, Ki = Rs*ωc（ωc = 2π*bandwidth_hz），要求 fc*Ts < 0.1。
 *  @param[in]  identified    已完成全部四项辨识（valid_mask == DPC_MOTOR_ID_ALL）的参数结构体。
 *  @param[in]  ts            电流环采样周期 [s]。
 *  @param[in]  bandwidth_hz  期望电流环闭环带宽 [Hz]。
 *  @param[in]  voltage_limit 电流环对称输出电压限幅 [V]。
 *  @param[out] out           输出 d/q PI 配置及电机物理参数（失败清零）。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针或非有限值；DPC_ERR_RANGE 带宽/参数越界。
 *  @note 输出结构体可直接填入 dpc_foc_current_cfg_f32_t。
 */
dpc_status_t dpc_motor_autotune_f32(const dpc_motor_id_result_f32_t *identified, dpc_f32_t ts, dpc_f32_t bandwidth_hz,
                                    dpc_f32_t voltage_limit, dpc_motor_autotune_out_f32_t *out)
{
    if (out == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_motor_autotune_out_f32_t empty = {0};
    *out                                            = empty;
    if ((identified == NULL) || !dpc_isfinite_f32(ts) || !dpc_isfinite_f32(bandwidth_hz) ||
        !dpc_isfinite_f32(voltage_limit) || !dpc_isfinite_f32(identified->rs) || !dpc_isfinite_f32(identified->ld) ||
        !dpc_isfinite_f32(identified->lq) || !dpc_isfinite_f32(identified->flux))
    {
        return DPC_ERR_PARAM;
    }
    if ((identified->valid_mask != DPC_MOTOR_ID_ALL) || (ts < 1.0e-6f) || (ts > 0.01f) || (bandwidth_hz <= 0.0f) ||
        (bandwidth_hz * ts >= 0.1f) || (voltage_limit < 0.1f) || (voltage_limit > 1000.0f) ||
        (identified->rs <= 0.0f) || (identified->rs > 100.0f) || (identified->ld <= 0.0f) || (identified->ld > 1.0f) ||
        (identified->lq <= 0.0f) || (identified->lq > 1.0f) || (identified->flux <= 0.0f) || (identified->flux > 10.0f))
    {
        return DPC_ERR_RANGE;
    }
    const dpc_f32_t        omega = 6.2831853071795865f * bandwidth_hz;
    const dpc_pi_cfg_f32_t d_cfg = {identified->ld * omega, identified->rs * omega, ts, -voltage_limit, voltage_limit};
    const dpc_pi_cfg_f32_t q_cfg = {identified->lq * omega, identified->rs * omega, ts, -voltage_limit, voltage_limit};
    if ((d_cfg.kp > 1.0e6f) || (q_cfg.kp > 1.0e6f) || (d_cfg.ki > 1.0e6f) || (q_cfg.ki > 1.0e6f))
    {
        return DPC_ERR_RANGE;
    }
    out->d    = d_cfg;
    out->q    = q_cfg;
    out->ld   = identified->ld;
    out->lq   = identified->lq;
    out->flux = identified->flux;
    return DPC_OK;
}
