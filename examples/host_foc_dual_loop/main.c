/* SPDX-License-Identifier: Apache-2.0 */
/** @file main.c
 *  @brief 端到端主机示例：编码器 PMSM FOC 双环 + FSM 状态机 + RateDiv 分频 + ParamShadow 无锁调参 + Scope 录波。
 */
#include "L3/app/common/dpc_fsm.h"
#include "L3/app/common/dpc_param_shadow.h"
#include "L3/app/common/dpc_ratediv.h"
#include "L3/app/common/dpc_scope_f32.h"
#include "L3/app/motor/foc/dpc_mc_foc_f32.h"
#include "dpc_dbg_proto.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

enum
{
    ST_IDLE  = 0u,
    ST_RUN   = 1u,
    ST_FAULT = 2u
};

enum
{
    EV_NONE  = 0u,
    EV_START = 1u,
    EV_STOP  = 2u,
    EV_FAULT = 3u
};

static const dpc_fsm_rule_t s_fsm_rules[] = {
    {ST_IDLE, EV_START, ST_RUN, 1u},
    {ST_RUN, EV_STOP, ST_IDLE, 2u},
    {ST_RUN, EV_FAULT, ST_FAULT, 3u},
    {ST_IDLE, EV_FAULT, ST_FAULT, 3u},
};

typedef struct
{
    dpc_f32_t speed_ref_rad_s;
} foc_runtime_cmd_t;

static int write_u32_file(const char *path, const uint32_t *words, uint32_t count)
{
    FILE *fp = fopen(path, "wb");
    if (fp == NULL)
    {
        return -1;
    }
    for (uint32_t i = 0u; i < count; ++i)
    {
        const unsigned char b[4] = {
            (unsigned char)(words[i] & 0xFFu),
            (unsigned char)((words[i] >> 8u) & 0xFFu),
            (unsigned char)((words[i] >> 16u) & 0xFFu),
            (unsigned char)((words[i] >> 24u) & 0xFFu),
        };
        if (fwrite(b, 1u, 4u, fp) != 4u)
        {
            (void)fclose(fp);
            return -1;
        }
    }
    (void)fclose(fp);
    return 0;
}

int main(int argc, char **argv)
{
    const char     *out_dir = (argc > 1) ? argv[1] : ".";
    const dpc_f32_t fs_fast = 20000.0f;
    const dpc_f32_t ts_fast = 1.0f / fs_fast;
    const dpc_f32_t ts_slow = 10.0f * ts_fast; /* 2 kHz 速度环 */

    /* 1. 初始化编码器 PMSM FOC 双环 */
    dpc_mc_foc_cfg_f32_t mcfg = {0};
    mcfg.current.d = (dpc_pi_cfg_f32_t){1.2f, 300.0f, ts_fast, -24.0f, 24.0f};
    mcfg.current.q = mcfg.current.d;
    mcfg.current.ld            = 0.0010f;
    mcfg.current.lq            = 0.0010f;
    mcfg.current.flux          = 0.025f;
    mcfg.current.duty_guard    = 0.02f;
    mcfg.current.dead_fraction = 0.0f;
    mcfg.current.dead_band     = 0.1f;
    mcfg.speed                 = (dpc_pi_cfg_f32_t){0.08f, 1.5f, ts_slow, -8.0f, 8.0f};
    mcfg.encoder               = (dpc_enc_inc_cfg_f32_t){4096u, 0u, 4u, 1};
    mcfg.speed_tau             = 0.003f;
    mcfg.speed_limit           = 250.0f;
    mcfg.current_trip          = 15.0f;
    mcfg.bus_min               = 20.0f;
    mcfg.bus_max               = 60.0f;

    dpc_mc_foc_f32_t motor;
    if (dpc_mc_foc_init_f32(&motor, &mcfg) != DPC_OK)
    {
        return 1;
    }

    /* 2. 初始化 L3 公共运行框架：FSM + RateDiv + ParamShadow + Scope */
    const dpc_fsm_cfg_t fcfg = {s_fsm_rules, 4u, 3u, ST_IDLE, 0u};
    dpc_fsm_t fsm;
    if (dpc_fsm_init(&fsm, &fcfg) != DPC_OK)
    {
        return 1;
    }

    const dpc_ratediv_cfg_t dcfg = {10u, 0u};
    dpc_ratediv_t speed_div;
    if (dpc_ratediv_init(&speed_div, &dcfg) != DPC_OK)
    {
        return 1;
    }

    foc_runtime_cmd_t cmd_init = {60.0f};
    uint32_t          w_init[1];
    (void)memcpy(w_init, &cmd_init, sizeof(w_init));
    dpc_param_shadow_t shadow;
    if (dpc_param_shadow_init(&shadow, w_init, 1u) != DPC_OK)
    {
        return 1;
    }

    const dpc_scope_cfg_f32_t scfg = {
        .trigger_level   = 30.0f,
        .depth           = 256u,
        .pre_trigger     = 16u,
        .decimation      = 10u, /* 2 kHz 采样，256 点覆盖 128 ms */
        .channel_count   = 3u,  /* omega_m [rad/s], iq [A], id [A] */
        .trigger_channel = 0u,
        .trigger_mode    = DPC_SCOPE_TRIG_RISING,
        .reserved        = 0u,
    };
    dpc_scope_f32_t scope;
    if ((dpc_scope_init_f32(&scope, &scfg) != DPC_OK) || (dpc_scope_arm_f32(&scope) != DPC_OK))
    {
        return 1;
    }

    /* 3. 启动状态机并运行 6000 拍（300 ms），中途通过 ParamShadow 在线提速至 100 rad/s */
    dpc_fsm_step_out_t fout;
    (void)dpc_fsm_step(&fsm, EV_START, &fout);

    dpc_f32_t id = 0.0f, iq = 0.0f, omega_m = 0.0f, theta_m = 0.0f;
    dpc_f32_t speed_ref = cmd_init.speed_ref_rad_s;
    const dpc_f32_t rs = 0.5f, ld = 0.0010f, lq = 0.0010f, flux = 0.025f;
    const dpc_f32_t j_inertia = 0.00025f, b_visc = 0.0004f;
    const dpc_f32_t vdc = 48.0f;

    for (uint32_t step = 0u; step < 6000u; ++step)
    {
        if (step == 3000u)
        {
            /* 模拟后台主循环在线无锁更新转速指令 */
            foc_runtime_cmd_t next_cmd = {100.0f};
            uint32_t          w_next[1];
            (void)memcpy(w_next, &next_cmd, sizeof(w_next));
            (void)dpc_param_shadow_publish(&shadow, w_next);
        }

        uint32_t w_active[1];
        if (dpc_param_shadow_consume(&shadow, w_active) != 0u)
        {
            foc_runtime_cmd_t active_cmd;
            (void)memcpy(&active_cmd, w_active, sizeof(active_cmd));
            speed_ref = active_cmd.speed_ref_rad_s;
        }

        const dpc_f32_t two_pi = 6.28318530718f;
        const uint32_t  enc    = (uint32_t)((theta_m / two_pi) * 4096.0f) % 4096u;
        const uint32_t  run_en = (fsm.state == ST_RUN) ? 1u : 0u;

        if (dpc_ratediv_step(&speed_div) != 0u)
        {
            dpc_mc_foc_slow_step_f32(&motor, enc, speed_ref, run_en);
        }

        /* 合成三相电流（反 Park + 反 Clarke） */
        const dpc_f32_t theta_e = fmodf(theta_m * 4.0f, two_pi);
        const dpc_f32_t s = sinf(theta_e), c = cosf(theta_e);
        const dpc_f32_t i_alpha = id * c - iq * s;
        const dpc_f32_t i_beta  = id * s + iq * c;
        const dpc_abc_f32_t i_abc = {
            i_alpha,
            -0.5f * i_alpha + 0.8660254f * i_beta,
            -0.5f * i_alpha - 0.8660254f * i_beta,
        };

        const dpc_mc_foc_in_f32_t in = {i_abc, vdc, enc, 1u, run_en};
        dpc_mc_foc_out_f32_t out;
        dpc_mc_foc_fast_step_f32(&motor, &in, &out);
        if ((out.pwm_enable == 0u) || (out.faults != 0u))
        {
            (void)dpc_fsm_step(&fsm, EV_FAULT, &fout);
            fprintf(stderr, "Unexpected FOC fault 0x%X at step %u\n", (unsigned)out.faults, (unsigned)step);
            return 1;
        }

        /* 推进简化表贴式 PMSM 机电模型 */
        const dpc_f32_t omega_e = 4.0f * omega_m;
        const dpc_f32_t vd      = out.control.voltage.d;
        const dpc_f32_t vq      = out.control.voltage.q;
        id += ts_fast * ((vd - rs * id + omega_e * lq * iq) / ld);
        iq += ts_fast * ((vq - rs * iq - omega_e * (ld * id + flux)) / lq);
        const dpc_f32_t te = 1.5f * 4.0f * flux * iq;
        omega_m += ts_fast * ((te - b_visc * omega_m) / j_inertia);
        theta_m += ts_fast * omega_m;
        if (theta_m >= two_pi)
        {
            theta_m -= two_pi;
        }

        const dpc_f32_t sc_in[3] = {omega_m, iq, id};
        (void)dpc_scope_push_f32(&scope, sc_in);
    }

    printf("[PMSM FOC Dual-Loop] final speed = %.2f rad/s (target %.1f), iq = %.3f A, id = %.3f A, shadow_gen=%u\n",
           (double)omega_m, (double)speed_ref, (double)iq, (double)id, (unsigned)shadow.generation);
    if ((fabsf(omega_m - 100.0f) > 5.0f) || (shadow.generation != 1u) || (scope.state != DPC_SCOPE_COMPLETE))
    {
        return 1;
    }

    static uint32_t frame_buf[1024];
    const uint32_t words = dpc_dbg_pack_scope(frame_buf, 1024u, 1u, &scope, fs_fast);
    char path[512];
    (void)snprintf(path, sizeof(path), "%s/foc_scope.dpck", out_dir);
    if ((words == 0u) || (write_u32_file(path, frame_buf, words) != 0))
    {
        return 1;
    }
    printf("PASS: dpck_host_foc_dual_loop completed -> %s\n", path);
    return 0;
}
