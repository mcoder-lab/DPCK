/* SPDX-License-Identifier: Apache-2.0 */
/** @file main.c
 *  @brief L3 公共运行框架全套串联示范工程（app_common + fsm + seq + ratediv + param_shadow + scope）。
 *  @details
 *    本示例模拟 100 kHz 主 PWM 中断与后台通信任务的协同运行：
 *      1. dpc_ratediv      ：将 100 kHz 主节拍错峰分频为 10 kHz 慢环（phase=0）与 1 kHz 序控（phase=5）；
 *      2. dpc_seq          ：管理 INIT -> SELF_TEST -> PRECHARGE -> SOFTSTART -> RUN -> FAULT -> RECOVERY；
 *      3. dpc_app_common   ：维护统一生命周期并由 dpc_app_pwm_permitted() 严格禁止预充期发 PWM；
 *      4. dpc_fsm          ：表驱动业务工作模式切换（STANDBY -> NORMAL -> BOOST_REF -> FAULT）；
 *      5. dpc_param_shadow ：后台在运行期无锁热发布新电压给定（12V -> 15V），快环 ISR 原子消费；
 *      6. dpc_scope_f32    ：3 通道上升沿触发录波（Vout / Vref / IL），并导出 .dpck 帧供上位机绘图。
 */
#include "L3/app/common/dpc_app_common.h"
#include "L3/app/common/dpc_fsm.h"
#include "L3/app/common/dpc_param_shadow.h"
#include "L3/app/common/dpc_ratediv.h"
#include "L3/app/common/dpc_scope_f32.h"
#include "L3/app/common/dpc_seq.h"
#include "L3/app/power/dcdc/dpc_buck_f32.h"
#include "dpc_dbg_proto.h"

#include <stdio.h>
#include <string.h>

/* 业务模式 FSM 状态与事件定义（无函数指针，兼容 MISRA / CLA）。 */
enum
{
    MODE_STANDBY = 0u,
    MODE_NORMAL  = 1u,
    MODE_HIGH_V  = 2u,
    MODE_FAULT   = 3u
};

enum
{
    EVT_RUN_ENTER  = 1u,
    EVT_STEP_UP    = 2u,
    EVT_FAULT_TRIP = 3u,
    EVT_RECOVERED  = 4u
};

enum
{
    ACT_NONE       = 0u,
    ACT_SET_12V    = 1u,
    ACT_SET_15V    = 2u,
    ACT_LOCK_FAULT = 3u
};

static uint32_t f32_to_u32(dpc_f32_t value)
{
    uint32_t bits = 0u;
    memcpy(&bits, &value, sizeof(bits));
    return bits;
}

static dpc_f32_t u32_to_f32(uint32_t bits)
{
    dpc_f32_t value = 0.0f;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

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

/* 48V -> 12V/15V 同步 Buck 连续平均对象（L=47uH, C=100uF, rL=0.15 Ohm, Rload=2.5 Ohm）。 */
static void step_buck_plant(dpc_f32_t duty, dpc_f32_t vin, dpc_f32_t ts, dpc_f32_t *il, dpc_f32_t *vout)
{
    const dpc_f32_t inv_l = 1.0f / 47.0e-6f;
    const dpc_f32_t inv_c = 1.0f / 100.0e-6f;
    const dpc_f32_t didt  = (duty * vin - (*vout) - 0.15f * (*il)) * inv_l;
    const dpc_f32_t dvdt  = ((*il) - (*vout) / 2.5f) * inv_c;
    *il += ts * didt;
    *vout += ts * dvdt;
}

int main(int argc, char **argv)
{
    const char     *out_dir = (argc > 1) ? argv[1] : ".";
    const dpc_f32_t fs_hz   = 100000.0f;
    const dpc_f32_t ts      = 1.0f / fs_hz;

    /* ------------------------------------------------------------------------
     * Step 1: 初始化 6 大公共运行框架 + 被控同步 Buck 拓扑
     * ------------------------------------------------------------------------ */

    /* 1.1 多速率分频器：10 kHz 监控（phase=0）与 1 kHz 序控（phase=5，错峰避免同拍抖动） */
    dpc_ratediv_t           div_10khz;
    dpc_ratediv_t           div_1khz;
    const dpc_ratediv_cfg_t div10_cfg = {10u, 0u};
    const dpc_ratediv_cfg_t div1_cfg  = {100u, 5u};
    if ((dpc_ratediv_init(&div_10khz, &div10_cfg) != DPC_OK) || (dpc_ratediv_init(&div_1khz, &div1_cfg) != DPC_OK))
    {
        return 1;
    }

    /* 1.2 通用电源启停时序框架（运行于 1 kHz，1 tick = 1 ms） */
    dpc_seq_t           seq;
    const dpc_seq_cfg_t seq_cfg = {
        2u,   /* self_test_ticks   : 2 ms 自检 */
        10u,  /* precharge_timeout : 10 ms 预充超时 */
        50u,  /* softstart_timeout : 50 ms 软启超时 */
        3u,   /* stop_ticks        : 3 ms 停机泄放 */
        3u,   /* recovery_delay    : 3 ms 故障冷静期 / 稳态清重试窗 */
        2u,   /* max_retries       : 最多允许 2 次自动恢复 */
        0u
    };
    if (dpc_seq_init(&seq, &seq_cfg) != DPC_OK)
    {
        return 2;
    }

    /* 1.3 L3 统一生命周期状态机（配合 dpc_app_pwm_permitted 严控发波门控） */
    dpc_app_lifecycle_t lc;
    if (dpc_app_lifecycle_init(&lc) != DPC_OK)
    {
        return 3;
    }

    /* 1.4 表驱动业务模式 FSM（纯常量转移表，零函数指针） */
    static const dpc_fsm_rule_t mode_rules[] = {
        {MODE_STANDBY, EVT_RUN_ENTER,  MODE_NORMAL, ACT_SET_12V},
        {MODE_NORMAL,  EVT_STEP_UP,    MODE_HIGH_V, ACT_SET_15V},
        {MODE_NORMAL,  EVT_FAULT_TRIP, MODE_FAULT,  ACT_LOCK_FAULT},
        {MODE_HIGH_V,  EVT_FAULT_TRIP, MODE_FAULT,  ACT_LOCK_FAULT},
        {MODE_FAULT,   EVT_RECOVERED,  MODE_STANDBY, ACT_SET_12V},
    };
    dpc_fsm_t           fsm;
    const dpc_fsm_cfg_t fsm_cfg = {mode_rules, 5u, 4u, MODE_STANDBY, 0u};
    if (dpc_fsm_init(&fsm, &fsm_cfg) != DPC_OK)
    {
        return 4;
    }

    /* 1.5 无锁双缓冲参数影子（后台通过 publish 热改电压参考，ISR 通过 consume 原子切换） */
    dpc_param_shadow_t shadow;
    uint32_t           init_words[1] = {f32_to_u32(12.0f)};
    if (dpc_param_shadow_init(&shadow, init_words, 1u) != DPC_OK)
    {
        return 5;
    }

    /* 1.6 多通道触发录波器：3 通道（Vout/Vref/IL），200 点，预触发 40 点，抽取 5（20 kHz） */
    dpc_scope_f32_t           scope;
    const dpc_scope_cfg_f32_t scope_cfg = {13.5f, 200u, 40u, 5u, 3u, 1u, DPC_SCOPE_TRIG_RISING, 0u};
    if ((dpc_scope_init_f32(&scope, &scope_cfg) != DPC_OK) || (dpc_scope_arm_f32(&scope) != DPC_OK))
    {
        return 6;
    }

    /* 1.7 同步 Buck 闭环控制器（电流型双闭环，48V -> 12V/15V） */
    dpc_buck_cfg_f32_t bcfg = {0};
    bcfg.mode               = DPC_BUCK_CURRENT_MODE;
    bcfg.ts                 = ts;
    bcfg.slew               = 2000.0f;
    bcfg.v_in_min           = 20.0f;
    bcfg.v_in_max           = 65.0f;
    bcfg.v_out_trip         = 22.0f;
    bcfg.current_trip       = 18.0f;
    bcfg.outer.kp           = 0.8f;
    bcfg.outer.ki           = 600.0f;
    bcfg.outer.ts           = ts;
    bcfg.outer.out_min      = 0.0f;
    bcfg.outer.out_max      = 14.0f;
    bcfg.inner.kp           = 0.04f;
    bcfg.inner.ki           = 400.0f;
    bcfg.inner.ts           = ts;
    bcfg.inner.out_min      = 0.0f;
    bcfg.inner.out_max      = 0.90f;
    dpc_buck_f32_t buck;
    if (dpc_buck_init_f32(&buck, &bcfg) != DPC_OK)
    {
        return 7;
    }

    /* ------------------------------------------------------------------------
     * Step 2: 模拟 60 ms 实时运行（6000 拍 @ 100 kHz）
     *   - 0~14 ms  : 上电自检 -> 母线预充（验证 INIT 态严禁 PWM） -> 软启进入 RUN (12V)
     *   - 18 ms    : 后台通过 param_shadow 热切目标电压 12V -> 15V，触发 scope 录波
     *   - 32 ms    : 注入 1 ms 可恢复瞬态故障，验证 seq + app_common 联锁封波与自动恢复
     *   - 55 ms    : 正常停机泄放
     * ------------------------------------------------------------------------ */
    dpc_f32_t     vin             = 10.0f; /* 母线电压从 10V 经预充升至 48V */
    dpc_f32_t     vout            = 0.0f;
    dpc_f32_t     il              = 0.0f;
    dpc_f32_t     active_vref     = 12.0f;
    uint32_t      slow_ticks      = 0u;
    uint32_t      seq_ticks       = 0u;
    uint32_t      init_pwm_ok     = 1u;
    uint32_t      shadow_swaps    = 0u;
    uint32_t      saw_fault       = 0u;
    uint32_t      saw_recovered   = 0u;
    dpc_seq_out_t seq_out         = {0};
    uint16_t      last_seq_state  = 0xFFFFu;

    for (uint32_t tick = 0u; tick < 6000u; ++tick)
    {
        /* (A) 快环 ISR 原子消费后台发布的新参数（若无待更新则 O(1) 返回 0） */
        uint32_t consumed_word = 0u;
        if (dpc_param_shadow_consume(&shadow, &consumed_word) != 0u)
        {
            active_vref = u32_to_f32(consumed_word);
            ++shadow_swaps;
        }

        /* (B) 10 kHz 慢环监控：模拟预充母线电压爬坡 */
        if (dpc_ratediv_step(&div_10khz) != 0u)
        {
            ++slow_ticks;
            if ((seq_out.precharge_en != 0u) && (vin < 48.0f))
            {
                vin += 1.5f;
                if (vin > 48.0f)
                {
                    vin = 48.0f;
                }
            }
        }

        /* (C) 1 kHz 序控与生命周期状态机（1 tick = 1 ms） */
        if (dpc_ratediv_step(&div_1khz) != 0u)
        {
            ++seq_ticks;
            const uint16_t cmd_enable    = (seq_ticks < 55u) ? 1u : 0u;
            const uint16_t ext_fault     = (seq_ticks == 32u) ? 1u : 0u;
            const uint16_t precharge_ok  = (vin >= 46.0f) ? 1u : 0u;
            const uint16_t softstart_ok  = (vout >= 11.4f) ? 1u : 0u;

            dpc_seq_in_t sin      = {0};
            sin.enable_cmd        = cmd_enable;
            sin.self_test_ok      = 1u;
            sin.precharge_ok      = precharge_ok;
            sin.softstart_done    = softstart_ok;
            sin.fault_active      = ext_fault;
            sin.fault_recoverable = 1u;
            if (dpc_seq_step(&seq, &sin, &seq_out) != DPC_OK)
            {
                return 8;
            }

            /* 同步推进统一生命周期状态机：
             * - 仅在自检/预充/软启/运行阶段置 enable=1，故障冷静期与停机期必须撤除使能；
             * - 处于 RECOVERY 冷静期且外部故障消失时，下发 clear_fault=1 安全复归 IDLE。 */
            const uint16_t lc_en = ((seq_out.state == DPC_SEQ_SELF_TEST) || (seq_out.state == DPC_SEQ_PRECHARGE) ||
                                    (seq_out.state == DPC_SEQ_SOFTSTART) || (seq_out.state == DPC_SEQ_RUN))
                                       ? 1u
                                       : 0u;
            dpc_app_lifecycle_in_t lcin = {0};
            lcin.enable                 = lc_en;
            lcin.init_done              = precharge_ok;
            lcin.softstart_done         = softstart_ok;
            lcin.stop_done              = (seq_out.state == DPC_SEQ_INIT) ? 1u : 0u;
            lcin.clear_fault            = (seq_out.state == DPC_SEQ_RECOVERY) ? 1u : 0u;
            lcin.active_faults          = (ext_fault != 0u) ? DPC_APP_FAULT_HW_TRIP : 0u;
            if (dpc_app_lifecycle_step(&lc, &lcin) != DPC_OK)
            {
                return 9;
            }
            if ((lc.state == DPC_APP_STATE_INIT) && (dpc_app_pwm_permitted(&lc) != 0u))
            {
                init_pwm_ok = 0u;
            }

            /* 同步驱动业务模式 FSM 与后台热改参 */
            dpc_fsm_step_out_t fout;
            if ((seq_out.state == DPC_SEQ_RUN) && (fsm.state == MODE_STANDBY))
            {
                (void)dpc_fsm_step(&fsm, EVT_RUN_ENTER, &fout);
            }
            if ((seq_ticks == 18u) && (fsm.state == MODE_NORMAL))
            {
                (void)dpc_fsm_step(&fsm, EVT_STEP_UP, &fout);
                if (fout.action_id == ACT_SET_15V)
                {
                    uint32_t w = f32_to_u32(15.0f);
                    if (dpc_param_shadow_publish(&shadow, &w) != DPC_OK)
                    {
                        return 10;
                    }
                }
            }
            if (ext_fault != 0u)
            {
                saw_fault = 1u;
                (void)dpc_fsm_step(&fsm, EVT_FAULT_TRIP, &fout);
            }
            else if ((saw_fault != 0u) && (seq_out.state == DPC_SEQ_RUN))
            {
                saw_recovered = 1u;
                (void)dpc_fsm_step(&fsm, EVT_RECOVERED, &fout);
            }

            if (seq_out.state != last_seq_state)
            {
                printf("  [t=%2u ms] seq=%u  lc=%-9s  pwm_ok=%u  fsm=%u  Vin=%.1fV  Vout=%.2fV  retries=%u\n",
                       (unsigned)seq_ticks, (unsigned)seq_out.state, dpc_app_state_name(lc.state),
                       (unsigned)dpc_app_pwm_permitted(&lc), (unsigned)fsm.state, (double)vin, (double)vout,
                       (unsigned)seq_out.retries_used);
                last_seq_state = seq_out.state;
            }
        }

        /* (D) 仅当序控许可 pwm_en 且生命周期许可发波时才使能 Buck 闭环 */
        const uint32_t    run_pwm = ((seq_out.pwm_en != 0u) && (dpc_app_pwm_permitted(&lc) != 0u)) ? 1u : 0u;
        dpc_buck_in_f32_t bin     = {vin, vout, il, active_vref, 1u, run_pwm};
        dpc_buck_out_f32_t bout;
        dpc_buck_fast_step_f32(&buck, &bin, &bout);
        if ((run_pwm == 0u) && (buck.fault.active != 0u))
        {
            (void)dpc_buck_clear_f32(&buck);
        }
        step_buck_plant((bout.pwm_enable != 0u) ? bout.duty : 0.0f, vin, ts, &il, &vout);

        /* (E) 推入 3 通道触发录波器（抓拍 12V -> 15V 热切动态响应） */
        const dpc_f32_t ch[3] = {vout, active_vref, il};
        if (dpc_scope_push_f32(&scope, ch) != DPC_OK)
        {
            return 11;
        }
    }

    /* ------------------------------------------------------------------------
     * Step 3: 导出触发录波帧 + 演示 force_trigger / abort 新接口 + 断言验收
     * ------------------------------------------------------------------------ */
    if ((init_pwm_ok == 0u) || (shadow_swaps != 1u) || (saw_fault == 0u) || (saw_recovered == 0u) ||
        (scope.state != DPC_SCOPE_COMPLETE))
    {
        fprintf(stderr, "FAIL common framework checks: init_pwm_ok=%u swaps=%u fault=%u rec=%u scope=%u\n",
                (unsigned)init_pwm_ok, (unsigned)shadow_swaps, (unsigned)saw_fault, (unsigned)saw_recovered,
                (unsigned)scope.state);
        return 12;
    }

    static uint32_t frame[DPC_DBG_HDR_WORDS + 4u + 3u * DPC_SCOPE_MAX_DEPTH + 1u];
    const uint32_t  nwords =
        dpc_dbg_pack_scope(frame, (uint32_t)(sizeof(frame) / sizeof(frame[0])), 1u, &scope, fs_hz);
    if (nwords == 0u)
    {
        return 13;
    }
    char path[512];
    (void)snprintf(path, sizeof(path), "%s/common_scope.dpck", out_dir);
    if (write_u32_file(path, frame, nwords) != 0)
    {
        return 14;
    }

    /* 演示手动强制触发与中止接口（v2.0.0 新增） */
    if ((dpc_scope_arm_f32(&scope) != DPC_OK) || (dpc_scope_force_trigger_f32(&scope) != DPC_OK) ||
        (dpc_scope_abort_f32(&scope) != DPC_OK))
    {
        return 15;
    }

    printf("PASS host_common_framework: ratediv(%u/%u) + seq + app_common + fsm + shadow(%u swap) + scope(%u words -> %s)\n",
           (unsigned)slow_ticks, (unsigned)seq_ticks, (unsigned)shadow_swaps, (unsigned)nwords, path);
    return 0;
}
