/* SPDX-License-Identifier: Apache-2.0 */
/** @file main.c
 *  @brief 端到端主机示例：48V -> 12V 同步 Buck 闭环 + 触发录波 + FRA 开环扫频。
 *  @details 演示 find_package(dpck) 外部接入、dpc_buck_f32、dpc_scope_f32、dpc_fra_f32
 *           以及 dpc_dbg_proto.h 导出，输出文件可直接由 python -m dpck_tools.debug 绘图分析。
 */
#include "L2/ctrl/observer/dpc_fra_f32.h"
#include "L3/app/common/dpc_scope_f32.h"
#include "L3/app/power/dcdc/dpc_buck_f32.h"
#include "dpc_dbg_proto.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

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

static void step_buck_plant(dpc_f32_t duty, dpc_f32_t vin, dpc_f32_t ts, dpc_f32_t *il, dpc_f32_t *vout)
{
    /* 48V -> 12V @ 6A 同步 Buck 平均模型：L = 47 uH, C = 100 uF, rL = 0.15 Ohm, Rload = 2.0 Ohm */
    const dpc_f32_t inv_l = 1.0f / 47.0e-6f;
    const dpc_f32_t inv_c = 1.0f / 100.0e-6f;
    const dpc_f32_t r_l   = 0.15f;
    const dpc_f32_t r_ld  = 2.0f;
    const dpc_f32_t didt  = (duty * vin - (*vout) - r_l * (*il)) * inv_l;
    const dpc_f32_t dvdt  = ((*il) - (*vout) / r_ld) * inv_c;
    *il += ts * didt;
    *vout += ts * dvdt;
}

static int run_buck_closed_loop(const char *out_dir)
{
    const dpc_f32_t fs_hz = 100000.0f;
    const dpc_f32_t ts    = 1.0f / fs_hz;

    dpc_buck_cfg_f32_t cfg = {0};
    cfg.mode         = DPC_BUCK_CURRENT_MODE;
    cfg.ts           = ts;
    cfg.slew         = 2400.0f; /* 5 ms 软启动到 12 V */
    cfg.v_in_min     = 36.0f;
    cfg.v_in_max     = 60.0f;
    cfg.v_out_trip   = 15.0f;
    cfg.current_trip = 14.0f;
    cfg.outer        = (dpc_pi_cfg_f32_t){0.65f, 900.0f, ts, 0.0f, 12.0f};
    cfg.inner        = (dpc_pi_cfg_f32_t){0.08f, 600.0f, ts, 0.0f, 0.90f};

    dpc_buck_f32_t buck;
    if (dpc_buck_init_f32(&buck, &cfg) != DPC_OK)
    {
        return -1;
    }

    const dpc_scope_cfg_f32_t sc_cfg = {
        .trigger_level   = 6.0f,
        .depth           = 256u,
        .pre_trigger     = 24u,
        .decimation      = 4u, /* 25 kHz 录波，256 点覆盖 10.24 ms */
        .channel_count   = 3u, /* Vout [V], IL [A], Duty [-] */
        .trigger_channel = 0u,
        .trigger_mode    = DPC_SCOPE_TRIG_RISING,
        .reserved        = 0u,
    };
    dpc_scope_f32_t scope;
    if ((dpc_scope_init_f32(&scope, &sc_cfg) != DPC_OK) || (dpc_scope_arm_f32(&scope) != DPC_OK))
    {
        return -1;
    }

    dpc_f32_t il   = 0.0f;
    dpc_f32_t vout = 0.0f;
    dpc_f32_t peak = 0.0f;
    dpc_buck_out_f32_t out = {0};

    for (uint32_t step = 0u; step < 3000u; ++step)
    {
        const dpc_buck_in_f32_t in = {
            .vin          = 48.0f,
            .vout         = vout,
            .il           = il,
            .reference    = 12.0f,
            .sample_valid = 1u,
            .enable       = 1u,
        };
        dpc_buck_fast_step_f32(&buck, &in, &out);
        if ((out.pwm_enable == 0u) || (out.faults != 0u))
        {
            fprintf(stderr, "Unexpected Buck fault 0x%X at step %u\n", (unsigned)out.faults, (unsigned)step);
            return -1;
        }
        step_buck_plant(out.duty, in.vin, ts, &il, &vout);
        if (vout > peak)
        {
            peak = vout;
        }
        const dpc_f32_t ch[3] = {vout, il, out.duty};
        (void)dpc_scope_push_f32(&scope, ch);
    }

    printf("[Buck Closed-Loop] final Vout = %.4f V (target 12.0 V), peak = %.4f V, IL = %.4f A, scope=%u\n",
           (double)vout, (double)peak, (double)il, (unsigned)scope.state);
    if ((fabsf(vout - 12.0f) > 0.15f) || (scope.state != DPC_SCOPE_COMPLETE))
    {
        return -1;
    }

    static uint32_t frame_buf[1024];
    const uint32_t words = dpc_dbg_pack_scope(frame_buf, 1024u, 1u, &scope, fs_hz);
    char path[512];
    (void)snprintf(path, sizeof(path), "%s/buck_scope.dpck", out_dir);
    if ((words == 0u) || (write_u32_file(path, frame_buf, words) != 0))
    {
        return -1;
    }
    return 0;
}

static int run_buck_plant_fra(const char *out_dir)
{
    /* 功率级从 12 V / 6 A 平衡点开始，在 LC 谐振区加密采样。 */
    const dpc_f32_t fs_hz = 100000.0f;
    const dpc_f32_t ts    = 1.0f / fs_hz;
    const dpc_f32_t duty_dc = (12.0f + 0.15f * 6.0f) / 48.0f;
    static const uint32_t spc_list[] = {
        500u, 400u, 320u, 250u, 200u, 160u, 125u, 110u, 100u, 90u, 80u, 72u, 65u, 60u, 56u, 53u,
        50u,  48u,  46u,  44u,  43u,  42u,  41u,  40u,  38u,  36u, 34u, 32u, 28u, 25u, 20u, 16u,
    };
    enum { point_count = sizeof(spc_list) / sizeof(spc_list[0]) };
    dpc_dbg_fra_point_t points[point_count];

    for (uint32_t i = 0u; i < point_count; ++i)
    {
        const uint32_t spc = spc_list[i];
        dpc_fra_cfg_f32_t fcfg = {
            .amplitude         = 0.015f,
            .samples_per_cycle = spc,
            .cycles            = 6u,
        };
        dpc_fra_f32_t fra;
        if (dpc_fra_init_f32(&fra, &fcfg) != DPC_OK)
        {
            return -1;
        }
        dpc_f32_t il   = 6.0f;
        dpc_f32_t vout = 12.0f;
        /* 每个频点至少预热 512 拍，按整周期结束，保持测量起始相位一致。 */
        const uint32_t warm_steps = ((512u + spc - 1u) / spc) * spc;
        for (uint32_t warm = 0u; warm < warm_steps; ++warm)
        {
            const dpc_f32_t inj = fcfg.amplitude * sinf(6.283185307f * (dpc_f32_t)(warm % spc) / (dpc_f32_t)spc);
            step_buck_plant(duty_dc + inj, 48.0f, ts, &il, &vout);
        }
        for (;;)
        {
            const dpc_f32_t inj = dpc_fra_injection_f32(&fra);
            step_buck_plant(duty_dc + inj, 48.0f, ts, &il, &vout);
            if (dpc_fra_sample_f32(&fra, vout - 12.0f) != 0u)
            {
                break;
            }
        }
        dpc_fra_result_f32_t res;
        if (dpc_fra_finish_f32(&fra, &res) != DPC_OK)
        {
            return -1;
        }
        const dpc_f32_t mag = sqrtf(res.real * res.real + res.imag * res.imag);
        dpc_f32_t ph_deg    = atan2f(res.imag, res.real) * (180.0f / 3.1415926535f);
        if (ph_deg > 0.0f)
        {
            ph_deg -= 360.0f;
        }
        points[i].freq_hz   = fs_hz / (dpc_f32_t)spc;
        points[i].mag_db    = 20.0f * log10f(mag > 1.0e-6f ? mag : 1.0e-6f);
        points[i].phase_deg = ph_deg;
    }

    enum { frame_words = DPC_DBG_HDR_WORDS + 1u + 3u * point_count };
    static uint32_t fra_buf[frame_words];
    const uint32_t words = dpc_dbg_pack_fra(fra_buf, frame_words, 2u, points, point_count);
    char path[512];
    (void)snprintf(path, sizeof(path), "%s/buck_fra.dpck", out_dir);
    if ((words == 0u) || (write_u32_file(path, fra_buf, words) != 0))
    {
        return -1;
    }
    printf("[Buck Plant FRA] swept %u frequencies (%.0f .. %.0f Hz) -> %s\n",
           (unsigned)point_count, (double)points[0].freq_hz, (double)points[point_count - 1u].freq_hz, path);
    return 0;
}

int main(int argc, char **argv)
{
    const char *out_dir = (argc > 1) ? argv[1] : ".";
    if (run_buck_closed_loop(out_dir) != 0)
    {
        return 1;
    }
    if (run_buck_plant_fra(out_dir) != 0)
    {
        return 1;
    }
    printf("PASS: dpck_host_buck_sim completed.\n");
    return 0;
}
