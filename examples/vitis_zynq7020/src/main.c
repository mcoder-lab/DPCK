/* SPDX-License-Identifier: Apache-2.0 */
/** @file main.c
 *  @brief Xilinx Vitis 2021.1 Zynq-7020（XC7Z020）参考示例工程：
 *         PS 20 kHz SCU 定时中断 + Buck 闭环 + FSM/RateDiv/ParamShadow/Scope + 调试帧导出。
 *
 *  @note 安全声明：本示例默认使用软件合成对象，不操作任何 PL PWM 或外部高压硬件。
 *        如需接入实际 PL PWM 与 XADC，请替换下方标注为 [BSP HOOK] 的采样与输出函数，
 *        并独立完成硬件过流/过压封波与死区验证。
 */
#include "xil_cache.h"
#include "xil_exception.h"
#include "xil_printf.h"
#include "xparameters.h"
#include "xscugic.h"
#include "xscutimer.h"
#include "xtime_l.h"

#include "L0/core/dpc_version.h"
#include "L3/app/common/dpc_fsm.h"
#include "L3/app/common/dpc_param_shadow.h"
#include "L3/app/common/dpc_ratediv.h"
#include "L3/app/common/dpc_scope_f32.h"
#include "L3/app/power/dcdc/dpc_buck_f32.h"
#include "dpc_dbg_proto.h"

#include <stdint.h>
#include <string.h>

#define DEMO_ISR_HZ          20000u
#define DEMO_TOTAL_TICKS     2000u /* 100 ms 示范窗口 */
#define DEMO_SCOPE_BUF_WORDS 1024u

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

/* 供 JTAG / XSCT mrd 导出的调试帧缓冲区（32 字节对齐，便于 Cache Flush） */
uint32_t g_dpck_scope_frame[DEMO_SCOPE_BUF_WORDS] __attribute__((aligned(32)));
volatile uint32_t g_dpck_scope_frame_words = 0u;

static XScuTimer          s_timer;
static XScuGic            s_gic;
static volatile uint32_t  s_tick_count = 0u;
static volatile uint32_t  s_tick_flag  = 0u;

/* 极简整数 ISR：不执行浮点运算，避免 ISR 浮点上下文开销；仅置位节拍标志。 */
static void timer_isr_handler(void *cb_ref)
{
    XScuTimer *tmr = (XScuTimer *)cb_ref;
    XScuTimer_ClearInterruptStatus(tmr);
    s_tick_count++;
    s_tick_flag = 1u;
}

static int bsp_timer_init_20khz(void)
{
    XScuTimer_Config *tcfg = XScuTimer_LookupConfig(XPAR_XSCUTIMER_0_DEVICE_ID);
    if (tcfg == NULL)
    {
        return -1;
    }
    if (XScuTimer_CfgInitialize(&s_timer, tcfg, tcfg->BaseAddr) != XST_SUCCESS)
    {
        return -1;
    }

    /* Cortex-A9 SCU Timer 时钟 = CPU_CLK / 2 */
    const uint32_t load_val = (uint32_t)((XPAR_PS7_CORTEXA9_0_CPU_CLK_FREQ_HZ / 2u) / DEMO_ISR_HZ) - 1u;
    XScuTimer_LoadTimer(&s_timer, load_val);
    XScuTimer_EnableAutoReload(&s_timer);

    XScuGic_Config *gcfg = XScuGic_LookupConfig(XPAR_SCUGIC_SINGLE_DEVICE_ID);
    if (gcfg == NULL)
    {
        return -1;
    }
    if (XScuGic_CfgInitialize(&s_gic, gcfg, gcfg->CpuBaseAddress) != XST_SUCCESS)
    {
        return -1;
    }

    Xil_ExceptionInit();
    Xil_ExceptionRegisterHandler(XIL_EXCEPTION_ID_IRQ_INT, (Xil_ExceptionHandler)XScuGic_InterruptHandler, &s_gic);
    if (XScuGic_Connect(&s_gic, XPAR_SCUTIMER_INTR, (Xil_ExceptionHandler)timer_isr_handler, &s_timer) != XST_SUCCESS)
    {
        return -1;
    }
    XScuGic_Enable(&s_gic, XPAR_SCUTIMER_INTR);
    XScuTimer_EnableInterrupt(&s_timer);
    Xil_ExceptionEnable();
    XScuTimer_Start(&s_timer);
    return 0;
}

/* [BSP HOOK] 替换为真实 XADC / 外部 ADC 读取与标定；此处使用 Buck 平均模型演示 */
static void bsp_plant_step(dpc_f32_t duty, dpc_f32_t vin, dpc_f32_t ts, dpc_f32_t *il, dpc_f32_t *vout)
{
    const dpc_f32_t inv_l = 1.0f / 220.0e-6f;
    const dpc_f32_t inv_c = 1.0f / 470.0e-6f;
    const dpc_f32_t r_l   = 0.15f;
    const dpc_f32_t r_ld  = 2.0f;
    *il += ts * ((duty * vin - (*vout) - r_l * (*il)) * inv_l);
    *vout += ts * (((*il) - (*vout) / r_ld) * inv_c);
}

/* [BSP HOOK] 替换为真实 PL AXI-PWM 占空比与使能寄存器写入 */
static void bsp_pl_pwm_apply(dpc_f32_t duty, uint32_t pwm_enable)
{
    (void)duty;
    (void)pwm_enable;
}

int main(void)
{
    const uint32_t ver = dpc_version_get();
    xil_printf("\r\n=== DPCK v%u.%u.%u Zynq-7020 Vitis 2021.1 Demo ===\r\n",
               (unsigned)((ver >> 16u) & 0xFFu), (unsigned)((ver >> 8u) & 0xFFu), (unsigned)(ver & 0xFFu));
    xil_printf("Config SHA256: %s\r\n", dpc_config_hash());

    const dpc_f32_t fs_hz = (dpc_f32_t)DEMO_ISR_HZ;
    const dpc_f32_t ts    = 1.0f / fs_hz;

    /* 1. 初始化同步 Buck 控制器（平均电流双 PI 模式） */
    dpc_buck_cfg_f32_t bcfg = {0};
    bcfg.mode         = DPC_BUCK_CURRENT_MODE;
    bcfg.ts           = ts;
    bcfg.slew         = 600.0f; /* 20 ms 软启动到 12 V */
    bcfg.v_in_min     = 36.0f;
    bcfg.v_in_max     = 60.0f;
    bcfg.v_out_trip   = 15.0f;
    bcfg.current_trip = 14.0f;
    bcfg.outer        = (dpc_pi_cfg_f32_t){0.6f, 450.0f, ts, 0.0f, 12.0f};
    bcfg.inner        = (dpc_pi_cfg_f32_t){0.08f, 350.0f, ts, 0.0f, 0.90f};

    dpc_buck_f32_t buck;
    if (dpc_buck_init_f32(&buck, &bcfg) != DPC_OK)
    {
        xil_printf("ERROR: dpc_buck_init_f32 failed\r\n");
        return -1;
    }

    /* 2. 初始化 L3 公共框架：FSM + RateDiv + ParamShadow + Scope */
    const dpc_fsm_cfg_t fcfg = {s_fsm_rules, 4u, 3u, ST_IDLE, 0u};
    dpc_fsm_t fsm;
    (void)dpc_fsm_init(&fsm, &fcfg);

    const dpc_ratediv_cfg_t rcfg = {20u, 0u}; /* 20 kHz / 20 = 1 kHz 慢速后台任务 */
    dpc_ratediv_t slow_div;
    (void)dpc_ratediv_init(&slow_div, &rcfg);

    const dpc_f32_t vref_init = 12.0f;
    uint32_t        w_init[1] = {dpc_dbg_f32_to_u32(vref_init)};
    dpc_param_shadow_t shadow;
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
    dpc_scope_f32_t scope;
    (void)dpc_scope_init_f32(&scope, &scfg);
    (void)dpc_scope_arm_f32(&scope);

    if (bsp_timer_init_20khz() != 0)
    {
        xil_printf("ERROR: SCU timer init failed\r\n");
        return -1;
    }

    dpc_fsm_step_out_t fout;
    (void)dpc_fsm_step(&fsm, EV_START, &fout);

    dpc_f32_t vout = 0.0f, il = 0.0f, vref = vref_init;
    uint32_t  processed = 0u;
    XTime     t_start = 0u, t_end = 0u;
    XTime_GetTime(&t_start);

    while (processed < DEMO_TOTAL_TICKS)
    {
        if (s_tick_flag == 0u)
        {
            continue;
        }
        s_tick_flag = 0u;

        /* 1 kHz 慢环：演示在第 1000 拍无锁修改目标电压 12.0 V -> 13.0 V */
        if ((dpc_ratediv_step(&slow_div) != 0u) && (processed == 1000u))
        {
            uint32_t w_new[1] = {dpc_dbg_f32_to_u32(13.0f)};
            (void)dpc_param_shadow_publish(&shadow, w_new);
        }

        uint32_t w_act[1];
        if (dpc_param_shadow_consume(&shadow, w_act) != 0u)
        {
            vref = dpc_dbg_u32_to_f32(w_act[0]);
        }

        const dpc_buck_in_f32_t in = {48.0f, vout, il, vref, 1u, (fsm.state == ST_RUN) ? 1u : 0u};
        dpc_buck_out_f32_t out;
        dpc_buck_fast_step_f32(&buck, &in, &out);
        bsp_pl_pwm_apply(out.duty, out.pwm_enable);
        if (out.faults != 0u)
        {
            (void)dpc_fsm_step(&fsm, EV_FAULT, &fout);
            break;
        }

        bsp_plant_step(out.duty, 48.0f, ts, &il, &vout);
        const dpc_f32_t sc_sample[3] = {vout, il, out.duty};
        (void)dpc_scope_push_f32(&scope, sc_sample);
        processed++;
    }

    XTime_GetTime(&t_end);
    XScuTimer_Stop(&s_timer);

    /* 将录波帧打包进 DDR 并刷新 Cache，便于 XSCT 通过 JTAG 直接导回 PC */
    if (scope.state == DPC_SCOPE_COMPLETE)
    {
        g_dpck_scope_frame_words = dpc_dbg_pack_scope(g_dpck_scope_frame, DEMO_SCOPE_BUF_WORDS, 1u, &scope, fs_hz);
        Xil_DCacheFlushRange((UINTPTR)g_dpck_scope_frame, g_dpck_scope_frame_words * 4u);
    }

    const uint32_t elapsed_us = (uint32_t)(((t_end - t_start) * 1000000ULL) / COUNTS_PER_SECOND);
    const int32_t  vout_mv    = (int32_t)(vout * 1000.0f);
    const int32_t  il_ma      = (int32_t)(il * 1000.0f);
    xil_printf("DONE: ticks=%u, elapsed=%u us, Vout=%d mV, IL=%d mA, state=%u\r\n",
               (unsigned)processed, (unsigned)elapsed_us, (int)vout_mv, (int)il_ma, (unsigned)fsm.state);
    xil_printf("SCOPE_FRAME: addr=0x%08X words=%u bytes=%u\r\n",
               (unsigned)(uintptr_t)g_dpck_scope_frame,
               (unsigned)g_dpck_scope_frame_words,
               (unsigned)(g_dpck_scope_frame_words * 4u));
    xil_printf("XSCT dump cmd: mrd -bin -file zynq_scope.dpck 0x%08X %u\r\n",
               (unsigned)(uintptr_t)g_dpck_scope_frame, (unsigned)g_dpck_scope_frame_words);

    for (;;)
    {
    }
}
