/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_vsg_pcs_f32.c
 *  @brief 三相构网型逆变器 / 储能 PCS 实现（VSG 摇摆方程 + 虚拟阻抗 + 预同步 + 双环 SVPWM）。
 *  @details
 *    控制框图：
 *      1. 虚拟同步机（VSG）有功摇摆方程：J*dω/dt = (P_ref - P)/ω_n - D_p*(ω - ω_n)，
 *         提供虚拟惯量与一次调频阻尼；无功下垂：E = E_n + k_q*(Q_ref - Q)；
 *      2. 预同步模式（PRESYNC）：通过锁相角差闭环微调 VSG 频率直至与网侧同频同相；
 *      3. 虚拟阻抗压降 v_ref = E - (R_v + jωL_v)*i_dq -> 电压外环 PI -> 电流内环 PI -> SVPWM。
 */
#include "L3/app/power/dcac/dpc_vsg_pcs_f32.h"
#include "L0/core/dpc_finite.h"
#include "L0/core/dpc_math_backend.h"
#include "L1/math/dpc_basic_f32.h"
#include <stddef.h>

/* 内部辅助：校验构网型 VSG/PCS 配置中的所有浮点参数有限性。 */
static uint32_t dpc_priv_vsg_finite(const dpc_vsg_pcs_cfg_f32_t *c)
{
    return (uint32_t)(dpc_isfinite_f32(c->ts) && dpc_isfinite_f32(c->omega_nom) && dpc_isfinite_f32(c->omega_min) &&
                      dpc_isfinite_f32(c->omega_max) && dpc_isfinite_f32(c->v_nom) && dpc_isfinite_f32(c->v_min) &&
                      dpc_isfinite_f32(c->v_max) && dpc_isfinite_f32(c->inertia_j) && dpc_isfinite_f32(c->damping_dp) &&
                      dpc_isfinite_f32(c->droop_kq) && dpc_isfinite_f32(c->virt_r) && dpc_isfinite_f32(c->virt_l) &&
                      dpc_isfinite_f32(c->filter_l) && dpc_isfinite_f32(c->power_tau) &&
                      dpc_isfinite_f32(c->sync_kp_angle) && dpc_isfinite_f32(c->sync_kp_volt) &&
                      dpc_isfinite_f32(c->sync_angle_tol) && dpc_isfinite_f32(c->sync_volt_tol) &&
                      dpc_isfinite_f32(c->bus_min) && dpc_isfinite_f32(c->bus_trip) && dpc_isfinite_f32(c->vac_trip) &&
                      dpc_isfinite_f32(c->current_trip) && dpc_isfinite_f32(c->current_limit) &&
                      dpc_isfinite_f32(c->duty_guard));
}

static void dpc_priv_vsg_reset(dpc_vsg_pcs_f32_t *pcs)
{
    dpc_pi_reset_f32(&pcs->vd_pi, 0.0f);
    dpc_pi_reset_f32(&pcs->vq_pi, 0.0f);
    dpc_pi_reset_f32(&pcs->id_pi, 0.0f);
    dpc_pi_reset_f32(&pcs->iq_pi, 0.0f);
    dpc_lpf1_reset_f32(&pcs->p_lpf, 0.0f);
    dpc_lpf1_reset_f32(&pcs->q_lpf, 0.0f);
    dpc_dsogi_pll_reset_f32(&pcs->grid_pll);
    pcs->omega          = pcs->omega_nom;
    pcs->theta          = 0.0f;
    pcs->sync_cnt       = 0u;
    pcs->grid_connected = 0u;
}

/** @brief 初始化三相构网型逆变器 / 储能 PCS（VSG 摇摆方程、虚拟阻抗、DSOGI 预同步与双环）。
 *  @details 预计算 1/(J*ωn) 与虚拟电抗 ωn*Lv；初始化功率 LPF、4 个 dq PI 与网侧 DSOGI-PLL；失败清零。
 *  @param[out] pcs VSG/PCS 实例指针（不可为 NULL）。
 *  @param[in]  cfg 配置结构体（含惯量 J、阻尼 Dp、无功下垂 kq、虚拟阻抗与预同步容差）。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针或非有限值；DPC_ERR_RANGE 参数越界。
 *  @note 初始化阶段调用；预同步与并网合闸依赖准确的 PCC 电网与电容三相电压采样。
 */
dpc_status_t dpc_vsg_pcs_init_f32(dpc_vsg_pcs_f32_t *pcs, const dpc_vsg_pcs_cfg_f32_t *cfg)
{
    if (pcs == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_vsg_pcs_f32_t empty = {0};
    *pcs                                 = empty;
    if ((cfg == NULL) || (dpc_priv_vsg_finite(cfg) == 0u))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->ts < 1.0e-6f) || (cfg->ts > 1.0e-3f) || (cfg->omega_min <= 0.0f) ||
        (cfg->omega_nom <= cfg->omega_min) || (cfg->omega_max <= cfg->omega_nom) || (cfg->omega_max > 1000.0f) ||
        (cfg->v_nom < 10.0f) || (cfg->v_nom > 2000.0f) || (cfg->v_min <= 0.0f) || (cfg->v_min >= cfg->v_nom) ||
        (cfg->v_max <= cfg->v_nom) || (cfg->v_max > 2.0f * cfg->v_nom) || (cfg->inertia_j < 1.0e-4f) ||
        (cfg->inertia_j > 1.0e4f) || (cfg->damping_dp <= 0.0f) || (cfg->damping_dp > 1.0e6f) ||
        (cfg->droop_kq < 0.0f) || (cfg->droop_kq > 1.0e3f) || (cfg->virt_r < 0.0f) || (cfg->virt_r > 100.0f) ||
        (cfg->virt_l < 0.0f) || (cfg->virt_l > 1.0f) || (cfg->filter_l < 1.0e-6f) || (cfg->filter_l > 1.0f) ||
        (cfg->power_tau < 1.0e-4f) || (cfg->power_tau > 1.0f) || (cfg->sync_kp_angle <= 0.0f) ||
        (cfg->sync_kp_angle > 500.0f) || (cfg->sync_kp_volt < 0.0f) || (cfg->sync_kp_volt > 1.0f) ||
        (cfg->sync_angle_tol <= 0.0f) || (cfg->sync_angle_tol > 0.5f) || (cfg->sync_volt_tol <= 0.0f) ||
        (cfg->sync_volt_tol >= cfg->v_nom) ||
        (cfg->sync_confirm < 10u) || (cfg->sync_confirm > 20000u) || (cfg->bus_min < 1.8f * cfg->v_nom) ||
        (cfg->bus_trip <= cfg->bus_min) || (cfg->bus_trip > 1.0e6f) || (cfg->vac_trip <= cfg->v_max) ||
        (cfg->vac_trip > 1.0e6f) || (cfg->current_limit <= 0.0f) || (cfg->current_trip <= cfg->current_limit) ||
        (cfg->current_trip > 1.0e5f) || (cfg->duty_guard < 0.0f) || (cfg->duty_guard > 0.1f) ||
        (cfg->v_pi.ts < cfg->ts) || (cfg->v_pi.ts > cfg->ts) || (cfg->i_pi.ts < cfg->ts) || (cfg->i_pi.ts > cfg->ts) ||
        (cfg->v_pi.kp > 1.0e6f) || (cfg->v_pi.ki > 1.0e6f) || (cfg->i_pi.kp > 1.0e6f) || (cfg->i_pi.ki > 1.0e6f) ||
        (cfg->grid_pll.srf.ts < cfg->ts) || (cfg->grid_pll.srf.ts > cfg->ts) ||
        (dpc_pi_init_f32(&pcs->vd_pi, &cfg->v_pi) != DPC_OK) ||
        (dpc_pi_init_f32(&pcs->vq_pi, &cfg->v_pi) != DPC_OK) ||
        (dpc_pi_init_f32(&pcs->id_pi, &cfg->i_pi) != DPC_OK) ||
        (dpc_pi_init_f32(&pcs->iq_pi, &cfg->i_pi) != DPC_OK) ||
        (dpc_lpf1_init_f32(&pcs->p_lpf, cfg->ts, cfg->power_tau) != DPC_OK) ||
        (dpc_lpf1_init_f32(&pcs->q_lpf, cfg->ts, cfg->power_tau) != DPC_OK) ||
        (dpc_dsogi_pll_init_f32(&pcs->grid_pll, &cfg->grid_pll) != DPC_OK))
    {
        *pcs = empty;
        return DPC_ERR_RANGE;
    }

    pcs->ts             = cfg->ts;
    pcs->omega_nom      = cfg->omega_nom;
    pcs->omega_min      = cfg->omega_min;
    pcs->omega_max      = cfg->omega_max;
    pcs->v_nom          = cfg->v_nom;
    pcs->inv_v_nom      = 1.0f / cfg->v_nom;
    pcs->v_min          = cfg->v_min;
    pcs->v_max          = cfg->v_max;
    pcs->inv_j_omega    = 1.0f / (cfg->inertia_j * cfg->omega_nom);
    pcs->damping_dp     = cfg->damping_dp;
    pcs->droop_kq       = cfg->droop_kq;
    pcs->virt_r         = cfg->virt_r;
    pcs->virt_x         = cfg->omega_nom * cfg->virt_l;
    pcs->filter_l       = cfg->filter_l;
    pcs->sync_kp_angle  = cfg->sync_kp_angle;
    pcs->sync_kp_volt   = cfg->sync_kp_volt;
    pcs->sync_angle_tol = cfg->sync_angle_tol;
    pcs->sync_volt_tol  = cfg->sync_volt_tol;
    pcs->bus_min        = cfg->bus_min;
    pcs->bus_trip       = cfg->bus_trip;
    pcs->vac_trip       = cfg->vac_trip;
    pcs->i_trip         = cfg->current_trip;
    pcs->i_limit        = cfg->current_limit;
    pcs->guard          = cfg->duty_guard;
    pcs->sync_confirm   = cfg->sync_confirm;
    pcs->omega          = cfg->omega_nom;
    pcs->theta          = 0.0f;
    pcs->ready          = 1u;
    return DPC_OK;
}

/* 内部辅助：校验采样/互锁/模式枚举、直流母线窗、电容过压与输出过流保护。 */
static uint32_t dpc_priv_vsg_check(const dpc_vsg_pcs_f32_t *pcs, const dpc_vsg_pcs_in_f32_t *in)
{
    uint32_t mask = 0u;
    if ((in->sample_valid != 1u) || (in->interlock_ok != 1u) || (in->enable > 1u) ||
        (in->mode > DPC_VSG_MODE_GRID_TIED) || (dpc_isfinite_f32(in->vbus) == 0u) ||
        (dpc_isfinite_f32(in->p_ref) == 0u) || (dpc_isfinite_f32(in->q_ref) == 0u) ||
        (dpc_isfinite_f32(in->v_cap.a) == 0u) || (dpc_isfinite_f32(in->v_cap.b) == 0u) ||
        (dpc_isfinite_f32(in->v_cap.c) == 0u) || (dpc_isfinite_f32(in->i_out.a) == 0u) ||
        (dpc_isfinite_f32(in->i_out.b) == 0u) || (dpc_isfinite_f32(in->i_out.c) == 0u) ||
        (dpc_isfinite_f32(in->v_grid.a) == 0u) || (dpc_isfinite_f32(in->v_grid.b) == 0u) ||
        (dpc_isfinite_f32(in->v_grid.c) == 0u))
    {
        return DPC_FAULT_INPUT;
    }
    if ((in->vbus < pcs->bus_min) || (in->vbus > pcs->bus_trip))
    {
        mask |= DPC_FAULT_BUS;
    }
    if ((in->v_cap.a >= pcs->vac_trip) || (in->v_cap.a <= -pcs->vac_trip) || (in->v_cap.b >= pcs->vac_trip) ||
        (in->v_cap.b <= -pcs->vac_trip) || (in->v_cap.c >= pcs->vac_trip) || (in->v_cap.c <= -pcs->vac_trip))
    {
        mask |= DPC_FAULT_OVERVOLTAGE;
    }
    if ((in->i_out.a >= pcs->i_trip) || (in->i_out.a <= -pcs->i_trip) || (in->i_out.b >= pcs->i_trip) ||
        (in->i_out.b <= -pcs->i_trip) || (in->i_out.c >= pcs->i_trip) || (in->i_out.c <= -pcs->i_trip))
    {
        mask |= DPC_FAULT_OVERCURRENT;
    }
    return mask;
}

/** @brief 三相构网型 VSG/PCS 快环单拍执行（功率测量 + 预同步校验 + 摇摆下垂 + 虚拟阻抗双环）。
 *  @details
 *    阶段 1：安全封波初始化并执行采样/母线/过压/过流保护（异常保持 armed=1）；
 *    阶段 2：计算三相瞬时有功/无功功率并经一阶低通滤波得到 p_meas / q_meas；
 *    阶段 3：PRESYNC/GRID_TIED 态运行 DSOGI-PLL，同时校核正序向量与本拍瞬时向量新鲜度，
 *           拒绝未经连续预同步或网侧突跳时直接并网；推进摇摆方程更新 ω、θ 与 Q-V 电动势 E；
 *    阶段 4：叠加 dq 虚拟阻抗压降，经电压外环与 ωL 解耦电流内环生成三相 SVPWM 占空比。
 *  @param[in,out] pcs 已初始化的 VSG/PCS 实例（单写者）。
 *  @param[in]     in  本拍电容/电网三相电压、输出电流、母线电压、P/Q 给定与运行模式。
 *  @param[out]    out 完全覆写的三相占空比、VSG 频率/角度、预同步误差与就绪标志、PWM 许可与故障位。
 *  @note 快环 ISR 调用；并网接触器仅允许在 out->sync_ready==1 时闭合。
 */
void dpc_vsg_pcs_fast_step_f32(dpc_vsg_pcs_f32_t *pcs, const dpc_vsg_pcs_in_f32_t *in, dpc_vsg_pcs_out_f32_t *out)
{
    if (out == NULL)
    {
        return;
    }
    static const dpc_vsg_pcs_out_f32_t zero_out = {0};
    *out                                        = zero_out;
    if ((pcs == NULL) || (pcs->ready == 0u))
    {
        out->faults = DPC_FAULT_INPUT;
        return;
    }
    if ((in == NULL) || (in->enable > 1u))
    {
        /* 输入缺失或使能非法时保持 armed=1，须明确观测到 enable==0 停机后才允许清故障。 */
        pcs->armed = 1u;
        dpc_fault_set(&pcs->fault, DPC_FAULT_INPUT);
        dpc_priv_vsg_reset(pcs);
        out->faults = pcs->fault.active;
        return;
    }
    if (in->enable == 0u)
    {
        dpc_priv_vsg_reset(pcs);
        pcs->armed  = 0u;
        out->faults = pcs->fault.active;
        return;
    }

    pcs->armed                  = 1u;
    const uint32_t sample_fault = dpc_priv_vsg_check(pcs, in);
    if (sample_fault != 0u)
    {
        dpc_fault_set(&pcs->fault, sample_fault);
    }

    if (pcs->fault.active != 0u)
    {
        dpc_priv_vsg_reset(pcs);
        out->faults = pcs->fault.active;
        return;
    }

    /* 1. αβ 瞬时有功/无功功率测量并一阶滤波 */
    dpc_ab_f32_t v_ab;
    dpc_ab_f32_t i_ab;
    dpc_clarke_f32(&in->v_cap, &v_ab);
    dpc_clarke_f32(&in->i_out, &i_ab);
    const dpc_f32_t p_inst = 1.5f * (v_ab.alpha * i_ab.alpha + v_ab.beta * i_ab.beta);
    const dpc_f32_t q_inst = 1.5f * (v_ab.beta * i_ab.alpha - v_ab.alpha * i_ab.beta);
    const dpc_f32_t p_meas = dpc_lpf1_run_f32(&pcs->p_lpf, p_inst);
    const dpc_f32_t q_meas = dpc_lpf1_run_f32(&pcs->q_lpf, q_inst);
    const dpc_f32_t vc_mag = dpc_port_sqrt_f32(v_ab.alpha * v_ab.alpha + v_ab.beta * v_ab.beta);

    /* 2. VSG 摇摆方程与 Q-V 无功下垂；预同步与并网切入均基于实测电容电压与本拍网侧实时校验 */
    dpc_f32_t sync_dw = 0.0f;
    dpc_f32_t sync_dv = 0.0f;

    if ((in->mode == DPC_VSG_MODE_PRESYNC) || (in->mode == DPC_VSG_MODE_GRID_TIED))
    {
        dpc_ab_f32_t vg_ab;
        dpc_clarke_f32(&in->v_grid, &vg_ab);
        const dpc_ab_f32_t vg_pu = {dpc_clamp_f32(vg_ab.alpha * pcs->inv_v_nom, -1.9f, 1.9f),
                                    dpc_clamp_f32(vg_ab.beta * pcs->inv_v_nom, -1.9f, 1.9f)};
        const uint32_t     pll_ok =
            (uint32_t)((dpc_dsogi_pll_run_f32(&pcs->grid_pll, &vg_pu) == DPC_OK) && (pcs->grid_pll.valid != 0u));
        dpc_f32_t vg_pos_mag  = 0.0f;
        dpc_f32_t vg_mag      = 0.0f;
        dpc_f32_t ang_err     = 0.0f;
        dpc_f32_t v_err       = 0.0f;
        uint32_t  sync_ok_now = 0u;

        if (pll_ok != 0u)
        {
            vg_pos_mag = dpc_port_sqrt_f32(pcs->grid_pll.positive.alpha * pcs->grid_pll.positive.alpha +
                                           pcs->grid_pll.positive.beta * pcs->grid_pll.positive.beta);
            vg_mag     = pcs->v_nom * vg_pos_mag;
            ang_err    = dpc_angle_diff_f32(pcs->grid_pll.pll.theta, pcs->theta);
            v_err      = vg_mag - vc_mag;
            out->sync_angle_err = ang_err;
            out->sync_volt_err  = v_err;

            dpc_sincos_f32_t tol_sc;
            dpc_trig_sincos_f32(pcs->sync_angle_tol, &tol_sc);
            /* 同时校验滤波后正序向量与本拍瞬时 vg_ab/v_ab 向量，防止网侧瞬时跳相在 PLL 滞后窗口内漏检。 */
            const dpc_f32_t vg_inst_mag = dpc_port_sqrt_f32(vg_ab.alpha * vg_ab.alpha + vg_ab.beta * vg_ab.beta);
            const dpc_f32_t v_inst_err  = vg_inst_mag - vc_mag;
            const dpc_f32_t denom       = vg_pos_mag * vc_mag;
            const dpc_f32_t inst_denom  = vg_inst_mag * vc_mag;
            dpc_f32_t       cos_vc      = -1.0f;
            dpc_f32_t       cos_inst    = -1.0f;
            if (denom > 1.0e-3f)
            {
                cos_vc = (pcs->grid_pll.positive.alpha * v_ab.alpha + pcs->grid_pll.positive.beta * v_ab.beta) / denom;
            }
            if (inst_denom > 1.0e-3f)
            {
                cos_inst = (vg_ab.alpha * v_ab.alpha + vg_ab.beta * v_ab.beta) / inst_denom;
            }
            const dpc_f32_t w_diff = pcs->grid_pll.pll.omega - pcs->omega;
            const dpc_f32_t w_tol  = 0.05f * pcs->omega_nom;
            if ((vg_mag >= pcs->v_min) && (vg_inst_mag >= pcs->v_min) && (vc_mag >= pcs->v_min) &&
                (ang_err > -pcs->sync_angle_tol) && (ang_err < pcs->sync_angle_tol) &&
                (v_err > -pcs->sync_volt_tol) && (v_err < pcs->sync_volt_tol) &&
                (v_inst_err > -pcs->sync_volt_tol) && (v_inst_err < pcs->sync_volt_tol) &&
                (cos_vc >= tol_sc.cos) && (cos_inst >= tol_sc.cos) && (w_diff > -w_tol) && (w_diff < w_tol))
            {
                sync_ok_now = 1u;
            }
        }

        if (in->mode == DPC_VSG_MODE_PRESYNC)
        {
            pcs->grid_connected = 0u;
            if (pll_ok != 0u)
            {
                sync_dw = dpc_clamp_f32(pcs->sync_kp_angle * ang_err, -20.0f, 20.0f);
                sync_dv = pcs->sync_kp_volt * v_err;
            }
            if (sync_ok_now != 0u)
            {
                if (pcs->sync_cnt < pcs->sync_confirm)
                {
                    ++pcs->sync_cnt;
                }
            }
            else
            {
                pcs->sync_cnt = 0u;
            }
            out->sync_ready = (pcs->sync_cnt >= pcs->sync_confirm) ? 1u : 0u;
        }
        else
        {
            /* 切入并网当拍必须同时满足已完成连续预同步计数且本拍实时电压/相角/频率合格。 */
            if (pcs->grid_connected == 0u)
            {
                if ((pcs->sync_cnt >= pcs->sync_confirm) && (sync_ok_now != 0u))
                {
                    pcs->grid_connected = 1u;
                }
                else
                {
                    dpc_fault_set(&pcs->fault, DPC_FAULT_BUS);
                    dpc_priv_vsg_reset(pcs);
                    *out        = zero_out;
                    out->faults = pcs->fault.active;
                    return;
                }
            }
            else if ((pll_ok == 0u) || (vg_mag < (0.5f * pcs->v_min)))
            {
                dpc_fault_set(&pcs->fault, DPC_FAULT_BUS);
                dpc_priv_vsg_reset(pcs);
                *out        = zero_out;
                out->faults = pcs->fault.active;
                return;
            }
            out->sync_ready = 1u;
        }
    }
    else
    {
        pcs->sync_cnt       = 0u;
        pcs->grid_connected = 0u;
        out->sync_ready     = 0u;
    }

    const dpc_f32_t domega = ((in->p_ref - p_meas) - pcs->damping_dp * (pcs->omega - pcs->omega_nom)) *
                             pcs->inv_j_omega;
    pcs->omega = dpc_clamp_f32(pcs->omega + pcs->ts * domega, pcs->omega_min, pcs->omega_max);
    const dpc_f32_t w_eff = dpc_clamp_f32(pcs->omega + sync_dw, pcs->omega_min, pcs->omega_max);
    pcs->theta            = dpc_angle_wrap_0_2pi_f32(pcs->theta + w_eff * pcs->ts);

    const dpc_f32_t e_mag = dpc_clamp_f32(pcs->v_nom + pcs->droop_kq * (in->q_ref - q_meas) + sync_dv, pcs->v_min,
                                          pcs->v_max);

    /* 3. 虚拟阻抗 + dq 电压外环 + 限幅 dq 电流内环 + ωL 解耦 */
    dpc_sincos_f32_t trig;
    dpc_dq_f32_t     v_dq;
    dpc_dq_f32_t     i_dq;
    dpc_trig_sincos_f32(pcs->theta, &trig);
    dpc_park_f32(&v_ab, &trig, &v_dq);
    dpc_park_f32(&i_ab, &trig, &i_dq);

    const dpc_f32_t vd_ref = e_mag - pcs->virt_r * i_dq.d + pcs->virt_x * i_dq.q;
    const dpc_f32_t vq_ref = -pcs->virt_r * i_dq.q - pcs->virt_x * i_dq.d;

    const dpc_f32_t id_ref = dpc_clamp_f32(dpc_pi_run_f32(&pcs->vd_pi, vd_ref - v_dq.d), -pcs->i_limit, pcs->i_limit);
    const dpc_f32_t iq_ref = dpc_clamp_f32(dpc_pi_run_f32(&pcs->vq_pi, vq_ref - v_dq.q), -pcs->i_limit, pcs->i_limit);

    const dpc_f32_t wl     = w_eff * pcs->filter_l;
    const dpc_f32_t vd_cmd = dpc_pi_run_f32(&pcs->id_pi, id_ref - i_dq.d) + v_dq.d - wl * i_dq.q;
    const dpc_f32_t vq_cmd = dpc_pi_run_f32(&pcs->iq_pi, iq_ref - i_dq.q) + v_dq.q + wl * i_dq.d;

    const dpc_f32_t    inv_vbus = 1.0f / in->vbus;
    const dpc_dq_f32_t v_norm   = {vd_cmd * inv_vbus, vq_cmd * inv_vbus};
    dpc_ab_f32_t       v_ab_norm;
    dpc_park_inv_f32(&v_norm, &trig, &v_ab_norm);
    dpc_svpwm_run_f32(&v_ab_norm, pcs->guard, &out->duty);

    if (!dpc_isfinite_f32(out->duty.a) || !dpc_isfinite_f32(out->duty.b) || !dpc_isfinite_f32(out->duty.c) ||
        !dpc_isfinite_f32(w_eff) || !dpc_isfinite_f32(pcs->theta) || !dpc_isfinite_f32(e_mag) ||
        !dpc_isfinite_f32(p_meas) || !dpc_isfinite_f32(q_meas))
    {
        dpc_fault_set(&pcs->fault, DPC_FAULT_NUMERIC);
        dpc_priv_vsg_reset(pcs);
        *out        = zero_out;
        out->faults = pcs->fault.active;
        return;
    }

    out->omega      = w_eff;
    out->theta      = pcs->theta;
    out->v_mag_ref  = e_mag;
    out->p_meas     = p_meas;
    out->q_meas     = q_meas;
    out->pwm_enable = 1u;
    out->faults     = 0u;
}

/** @brief 停机确认（armed==0）后清除 VSG/PCS 故障锁存并复位同步、功率滤波与双环状态。
 *  @param[in,out] pcs 已初始化的 VSG/PCS 实例。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_STATE 未初始化或未确认停机。
 *  @note 须先观测 enable==0 停机后再显式调用。
 */
dpc_status_t dpc_vsg_pcs_clear_f32(dpc_vsg_pcs_f32_t *pcs)
{
    if (pcs == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((pcs->ready == 0u) || (pcs->armed != 0u))
    {
        return DPC_ERR_STATE;
    }
    dpc_fault_clear(&pcs->fault, pcs->fault.active);
    dpc_priv_vsg_reset(pcs);
    return DPC_OK;
}
