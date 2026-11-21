/* SPDX-License-Identifier: Apache-2.0 */
/** @file main.c
 *  @brief TI Code Composer Studio 12.8.0（TMS320F28377S C28x + CLA1）原生示例工程。
 *  @details 零第三方 SDK 依赖即可直接导入 CCS 12.8.0 编译链接，演示：
 *           1. 48V -> 12V 同步 Buck 闭环（dpc_buck_f32）+ 软启动与保护；
 *           2. L3 公共框架协同（dpc_fsm、dpc_ratediv、dpc_param_shadow、dpc_scope_f32）；
 *           3. C28x 侧初始化 CLA1 消息 RAM 参数，供 Cla1Task1 实时执行；
 *           4. 通过 dpc_dbg_proto.h 将录波帧写入全局 RAM，方便 CCS Memory Browser 导出绘图。
 *
 *  @note 安全声明：本示例默认不配置物理 ePWM 或高压硬件；接入真实功率板时，请在
 *        [BSP HOOK] 处连接 C2000Ware DriverLib 的 ADC/ePWM/TripZone 硬件保护。
 */
#include "L0/core/dpc_version.h"
#include "L3/app/common/dpc_fsm.h"
#include "L3/app/common/dpc_param_shadow.h"
#include "L3/app/common/dpc_ratediv.h"
#include "L3/app/common/dpc_scope_f32.h"
#include "L3/app/power/dcdc/dpc_buck_f32.h"
#include "dpc_dbg_proto.h"
#include "dpck_cla_shared.h"

#include <stdint.h>

#define DEMO_SCOPE_BUF_WORDS 1024u

#pragma DATA_SECTION(g_cpu_to_cla, "CpuToCla1MsgRAM")
volatile dpck_cpu_to_cla_t g_cpu_to_cla;

#pragma DATA_SECTION(g_cla_to_cpu, "Cla1ToCpuMsgRAM")
volatile dpck_cla_to_cpu_t g_cla_to_cpu;

/* 供 CCS Expressions / Memory Browser 查看或导出的调试观测变量 */
volatile uint32_t g_dpck_version           = 0u;
volatile uint32_t g_dpck_demo_done         = 0u;
volatile uint32_t g_dpck_demo_faults       = 0u;
volatile dpc_f32_t g_dpck_final_vout       = 0.0f;
volatile dpc_f32_t g_dpck_final_il         = 0.0f;
volatile uint32_t g_dpck_scope_frame_words = 0u;
uint32_t          g_dpck_scope_frame[DEMO_SCOPE_BUF_WORDS];

enum
{
    ST_IDLE  = 0u,
    ST_RUN   = 1u,
    ST_FAULT = 2u
};

enum
{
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

/* [BSP HOOK] 替换为真实 ADC 读取与 ePWM 占空比/TripZone 驱动 */
static void bsp_plant_step(dpc_f32_t duty, dpc_f32_t vin, dpc_f32_t ts, dpc_f32_t *il, dpc_f32_t *vout)
{
    const dpc_f32_t inv_l = 1.0f / 47.0e-6f;
    const dpc_f32_t inv_c = 1.0f / 100.0e-6f;
    const dpc_f32_t r_l   = 0.15f;
    const dpc_f32_t r_ld  = 2.0f;
    *il += ts * ((duty * vin - (*vout) - r_l * (*il)) * inv_l);
    *vout += ts * (((*il) - (*vout) / r_ld) * inv_c);
}

static void bsp_epwm_apply(dpc_f32_t duty, uint32_t pwm_enable)
{
    (void)duty;
    (void)pwm_enable;
}

static void demo_prepare_cla_mailbox(dpc_f32_t ts)
{
    /* 在 CPU 侧通过初始化校验后将参数装入 CpuToCla1MsgRAM，供 CLA1 任务触发。 */
    dpc_pi_f32_t           pi_cpu;
    const dpc_pi_cfg_f32_t pcfg = {0.5f, 200.0f, ts, -24.0f, 24.0f};
    if (dpc_pi_init_f32(&pi_cpu, &pcfg) == DPC_OK)
    {
        g_cpu_to_cla.pi_init.kp           = pi_cpu.kp;
        g_cpu_to_cla.pi_init.ki_ts        = pi_cpu.ki_ts;
        g_cpu_to_cla.pi_init.out_min      = pi_cpu.out_min;
        g_cpu_to_cla.pi_init.out_max      = pi_cpu.out_max;
        g_cpu_to_cla.pi_init.integ        = pi_cpu.integ;
        g_cpu_to_cla.pi_init.out          = pi_cpu.out;
        g_cpu_to_cla.pi_init.is_saturated = pi_cpu.is_saturated;
        g_cpu_to_cla.command              = DPCK_CLA_CMD_LOAD_PI;
        g_cpu_to_cla.sequence             = 1u;
    }
}

/* 真实 TMS320F28377S 芯片上电默认开启硬件看门狗，无需任何 SDK 头文件即可通过 WDCR 关闭。 */
static void bsp_disable_watchdog(void)
{
#ifdef __TMS320C28XX__
    volatile uint16_t *const wdcr = (volatile uint16_t *)0x007029u;
    __eallow();
    *wdcr = 0x0068u;
    __edis();
#endif
}

int main(void)
{
    bsp_disable_watchdog();
    g_dpck_version = dpc_version_get();

    const dpc_f32_t fs_hz = 100000.0f;
    const dpc_f32_t ts    = 1.0f / fs_hz;

    demo_prepare_cla_mailbox(ts);

    /* 1. 初始化同步 Buck 控制器 */
    dpc_buck_cfg_f32_t bcfg = {0};
    bcfg.mode         = DPC_BUCK_CURRENT_MODE;
    bcfg.ts           = ts;
    bcfg.slew         = 2400.0f;
    bcfg.v_in_min     = 36.0f;
    bcfg.v_in_max     = 60.0f;
    bcfg.v_out_trip   = 15.0f;
    bcfg.current_trip = 14.0f;
    bcfg.outer        = (dpc_pi_cfg_f32_t){0.65f, 900.0f, ts, 0.0f, 12.0f};
    bcfg.inner        = (dpc_pi_cfg_f32_t){0.08f, 600.0f, ts, 0.0f, 0.90f};

    static dpc_buck_f32_t buck;
    if (dpc_buck_init_f32(&buck, &bcfg) != DPC_OK)
    {
        g_dpck_demo_faults = 0xFFFFFFFFu;
        for (;;)
        {
        }
    }

    /* 2. 初始化 L3 公共运行框架 */
    const dpc_fsm_cfg_t fcfg = {s_fsm_rules, 4u, 3u, ST_IDLE, 0u};
    static dpc_fsm_t    fsm;
    (void)dpc_fsm_init(&fsm, &fcfg);

    const dpc_ratediv_cfg_t rcfg = {10u, 0u};
    static dpc_ratediv_t    slow_div;
    (void)dpc_ratediv_init(&slow_div, &rcfg);

    const dpc_f32_t vref_init = 12.0f;
    uint32_t        w_init[1] = {dpc_dbg_f32_to_u32(vref_init)};
    static dpc_param_shadow_t shadow;
    (void)dpc_param_shadow_init(&shadow, w_init, 1u);

    const dpc_scope_cfg_f32_t scfg = {
        .trigger_level   = 6.0f,
        .depth           = 256u,
        .pre_trigger     = 24u,
        .decimation      = 4u,
        .channel_count   = 3u,
        .trigger_channel = 0u,
        .trigger_mode    = DPC_SCOPE_TRIG_RISING,
        .reserved        = 0u,
    };
    static dpc_scope_f32_t scope;
    (void)dpc_scope_init_f32(&scope, &scfg);
    (void)dpc_scope_arm_f32(&scope);

    dpc_fsm_step_out_t fout;
    (void)dpc_fsm_step(&fsm, EV_START, &fout);

    dpc_f32_t vout = 0.0f, il = 0.0f, vref = vref_init;
    for (uint32_t step = 0u; step < 3000u; ++step)
    {
        if ((dpc_ratediv_step(&slow_div) != 0u) && (step == 1500u))
        {
            uint32_t w_new[1] = {dpc_dbg_f32_to_u32(12.5f)};
            (void)dpc_param_shadow_publish(&shadow, w_new);
        }

        uint32_t w_act[1];
        if (dpc_param_shadow_consume(&shadow, w_act) != 0u)
        {
            vref = dpc_dbg_u32_to_f32(w_act[0]);
        }

        const dpc_buck_in_f32_t in = {48.0f, vout, il, vref, 1u, (fsm.state == ST_RUN) ? 1u : 0u};
        dpc_buck_out_f32_t      out;
        dpc_buck_fast_step_f32(&buck, &in, &out);
        bsp_epwm_apply(out.duty, out.pwm_enable);
        if (out.faults != 0u)
        {
            g_dpck_demo_faults = out.faults;
            (void)dpc_fsm_step(&fsm, EV_FAULT, &fout);
            break;
        }

        bsp_plant_step(out.duty, 48.0f, ts, &il, &vout);
        const dpc_f32_t sc_sample[3] = {vout, il, out.duty};
        (void)dpc_scope_push_f32(&scope, sc_sample);
    }

    if (scope.state == DPC_SCOPE_COMPLETE)
    {
        g_dpck_scope_frame_words = dpc_dbg_pack_scope(g_dpck_scope_frame, DEMO_SCOPE_BUF_WORDS, 1u, &scope, fs_hz);
    }
    g_dpck_final_vout = vout;
    g_dpck_final_il   = il;
    g_dpck_demo_done  = 0xC0DE1100u;

    for (;;)
    {
    }
}
