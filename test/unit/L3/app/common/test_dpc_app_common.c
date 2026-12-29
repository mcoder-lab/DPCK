/* SPDX-License-Identifier: Apache-2.0 */
/** @file test_dpc_app_common.c
 *  @brief L3 公共运行框架（FSM / RateDiv / ParamShadow / Seq / Scope）单元测试。
 */
#include "L3/app/common/dpc_fsm.h"
#include "L3/app/common/dpc_param_shadow.h"
#include "L3/app/common/dpc_ratediv.h"
#include "L3/app/common/dpc_scope_f32.h"
#include "L3/app/common/dpc_seq.h"
#include "dpc_test_fp.h"
#include "dpc_test_nonfinite_f32.h"
#include "unity.h"
#include <stddef.h>

void setUp(void) {}
void tearDown(void) {}

static void test_fsm_table_and_guards(void)
{
    static const dpc_fsm_rule_t rules[3] = {
        {0u, 1u, 1u, 10u},
        {1u, 2u, 2u, 20u},
        {2u, 3u, 0u, 30u},
    };
    static const dpc_fsm_rule_t bad_rule[1] = {{0u, 1u, 3u, 0u}};
    const dpc_fsm_cfg_t         cfg         = {rules, 3u, 3u, 0u, 0u};
    dpc_fsm_cfg_t               bad_cfg     = cfg;
    dpc_fsm_t                   fsm         = {0};
    dpc_fsm_step_out_t          out;

    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_fsm_init(NULL, &cfg));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_fsm_init(&fsm, NULL));
    bad_cfg.rules = NULL;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_fsm_init(&fsm, &bad_cfg));
    bad_cfg             = cfg;
    bad_cfg.state_count = 0u;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_fsm_init(&fsm, &bad_cfg));
    bad_cfg             = cfg;
    bad_cfg.state_count = DPC_FSM_MAX_STATES + 1u;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_fsm_init(&fsm, &bad_cfg));
    bad_cfg            = cfg;
    bad_cfg.rule_count = 0u;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_fsm_init(&fsm, &bad_cfg));
    bad_cfg               = cfg;
    bad_cfg.initial_state = 3u;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_fsm_init(&fsm, &bad_cfg));
    bad_cfg            = cfg;
    bad_cfg.rules      = bad_rule;
    bad_cfg.rule_count = 1u;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_fsm_init(&fsm, &bad_cfg));

    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_fsm_reset(NULL, 0u));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_STATE, dpc_fsm_reset(&fsm, 0u));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_fsm_step(&fsm, 1u, NULL));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_fsm_step(NULL, 1u, &out));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_STATE, dpc_fsm_step(&fsm, 1u, &out));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_fsm_force(NULL, 0u));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_STATE, dpc_fsm_force(&fsm, 0u));

    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_fsm_init(&fsm, &cfg));
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_fsm_step(&fsm, 99u, &out));
    TEST_ASSERT_EQUAL_UINT16(0u, out.transitioned);
    TEST_ASSERT_EQUAL_UINT32(1u, fsm.state_ticks);

    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_fsm_step(&fsm, 1u, &out));
    TEST_ASSERT_EQUAL_UINT16(1u, out.transitioned);
    TEST_ASSERT_EQUAL_UINT16(1u, out.state);
    TEST_ASSERT_EQUAL_UINT16(0u, out.prev_state);
    TEST_ASSERT_EQUAL_UINT16(10u, out.action_id);
    TEST_ASSERT_EQUAL_UINT32(1u, fsm.transitions);

    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_fsm_force(&fsm, 3u));
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_fsm_force(&fsm, 2u));
    TEST_ASSERT_EQUAL_UINT16(2u, fsm.state);
    TEST_ASSERT_EQUAL_UINT16(1u, fsm.prev_state);
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_fsm_reset(&fsm, 3u));
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_fsm_reset(&fsm, 0u));
    TEST_ASSERT_EQUAL_UINT32(0u, fsm.transitions);
}

static void test_ratediv_phase_stagger_and_guards(void)
{
    const dpc_ratediv_cfg_t cfg_a = {4u, 0u};
    const dpc_ratediv_cfg_t cfg_b = {4u, 2u};
    const dpc_ratediv_cfg_t bad_p = {0u, 0u};
    const dpc_ratediv_cfg_t bad_o = {4u, 4u};
    dpc_ratediv_t           a     = {0};
    dpc_ratediv_t           b     = {0};

    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_ratediv_init(NULL, &cfg_a));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_ratediv_init(&a, NULL));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_ratediv_init(&a, &bad_p));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_ratediv_init(&a, &bad_o));
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_ratediv_step(NULL));
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_ratediv_step(&a));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_ratediv_reset(NULL, 0u));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_STATE, dpc_ratediv_reset(&a, 0u));

    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_ratediv_init(&a, &cfg_a));
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_ratediv_init(&b, &cfg_b));
    uint32_t overlap = 0u;
    for (uint32_t i = 0u; i < 12u; ++i)
    {
        const uint32_t fa = dpc_ratediv_step(&a);
        const uint32_t fb = dpc_ratediv_step(&b);
        if ((fa != 0u) && (fb != 0u))
        {
            ++overlap;
        }
    }
    TEST_ASSERT_EQUAL_UINT32(0u, overlap);
    TEST_ASSERT_EQUAL_UINT32(3u, a.ticks);
    TEST_ASSERT_EQUAL_UINT32(3u, b.ticks);
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_ratediv_reset(&a, 4u));
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_ratediv_reset(&a, 3u));
    TEST_ASSERT_EQUAL_UINT32(1u, dpc_ratediv_step(&a));
}

static void test_param_shadow_lockfree_protocol(void)
{
    const uint32_t     init_w[4] = {10u, 20u, 30u, 40u};
    const uint32_t     upd1_w[4] = {11u, 22u, 33u, 44u};
    const uint32_t     upd2_w[4] = {55u, 66u, 77u, 88u};
    uint32_t           dst[4]    = {0u, 0u, 0u, 0u};
    dpc_param_shadow_t sh        = {0};

    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_param_shadow_init(NULL, init_w, 4u));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_param_shadow_init(&sh, NULL, 4u));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_param_shadow_init(&sh, init_w, 0u));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_param_shadow_init(&sh, init_w, DPC_PARAM_SHADOW_MAX_WORDS + 1u));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_param_shadow_publish(NULL, upd1_w));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_param_shadow_publish(&sh, NULL));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_STATE, dpc_param_shadow_publish(&sh, upd1_w));
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_param_shadow_consume(NULL, dst));
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_param_shadow_consume(&sh, dst));
    TEST_ASSERT_NULL(dpc_param_shadow_active(NULL));
    TEST_ASSERT_NULL(dpc_param_shadow_active(&sh));

    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_param_shadow_init(&sh, init_w, 4u));
    const uint32_t *act = dpc_param_shadow_active(&sh);
    TEST_ASSERT_NOT_NULL(act);
    TEST_ASSERT_EQUAL_UINT32(10u, act[0]);
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_param_shadow_consume(&sh, dst));

    /* 后台发布第一批，未消费前禁止覆写。 */
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_param_shadow_publish(&sh, upd1_w));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_STATE, dpc_param_shadow_publish(&sh, upd2_w));
    /* 快环未消费前读取活动槽仍是旧参数。 */
    TEST_ASSERT_EQUAL_UINT32(10u, dpc_param_shadow_active(&sh)[0]);

    /* 快环消费并切换。 */
    TEST_ASSERT_EQUAL_UINT32(1u, dpc_param_shadow_consume(&sh, dst));
    TEST_ASSERT_EQUAL_UINT32(11u, dst[0]);
    TEST_ASSERT_EQUAL_UINT32(44u, dst[3]);
    TEST_ASSERT_EQUAL_UINT32(1u, sh.generation);
    TEST_ASSERT_EQUAL_UINT32(0u, dpc_param_shadow_consume(&sh, dst));

    /* 消费后后台可继续发布第二批，并支持零拷贝 consume(NULL)。 */
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_param_shadow_publish(&sh, upd2_w));
    TEST_ASSERT_EQUAL_UINT32(1u, dpc_param_shadow_consume(&sh, NULL));
    TEST_ASSERT_EQUAL_UINT32(2u, sh.generation);
    TEST_ASSERT_EQUAL_UINT32(55u, dpc_param_shadow_active(&sh)[0]);
    TEST_ASSERT_EQUAL_UINT32(88u, dpc_param_shadow_active(&sh)[3]);
}

static void test_seq_lifecycle_timeouts_and_recovery(void)
{
    const dpc_seq_cfg_t cfg   = {2u, 3u, 3u, 2u, 2u, 1u, 0u};
    dpc_seq_cfg_t       bad_c = cfg;
    dpc_seq_t           seq   = {0};
    dpc_seq_in_t        in    = {0};
    dpc_seq_out_t       out;

    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_seq_init(NULL, &cfg));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_seq_init(&seq, NULL));
    bad_c.self_test_ticks = 0u;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_seq_init(&seq, &bad_c));
    bad_c             = cfg;
    bad_c.max_retries = 101u;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_seq_init(&seq, &bad_c));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_seq_reset(NULL));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_STATE, dpc_seq_reset(&seq));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_seq_step(&seq, &in, NULL));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_seq_step(NULL, &in, &out));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_seq_step(&seq, NULL, &out));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_STATE, dpc_seq_step(&seq, &in, &out));

    /* 正常完整启动→运行→停机流程。 */
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_seq_init(&seq, &cfg));
    in.enable_cmd   = 1u;
    in.self_test_ok = 1u;
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_seq_step(&seq, &in, &out));
    TEST_ASSERT_EQUAL_UINT16(DPC_SEQ_SELF_TEST, out.state);
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_seq_step(&seq, &in, &out));
    TEST_ASSERT_EQUAL_UINT16(DPC_SEQ_SELF_TEST, out.state);
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_seq_step(&seq, &in, &out));
    TEST_ASSERT_EQUAL_UINT16(DPC_SEQ_PRECHARGE, out.state);
    TEST_ASSERT_EQUAL_UINT16(1u, out.precharge_en);
    TEST_ASSERT_EQUAL_UINT16(0u, out.pwm_en);

    in.precharge_ok = 1u;
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_seq_step(&seq, &in, &out));
    TEST_ASSERT_EQUAL_UINT16(DPC_SEQ_SOFTSTART, out.state);
    TEST_ASSERT_EQUAL_UINT16(1u, out.pwm_en);
    TEST_ASSERT_EQUAL_UINT16(1u, out.softstart_en);

    in.softstart_done = 1u;
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_seq_step(&seq, &in, &out));
    TEST_ASSERT_EQUAL_UINT16(DPC_SEQ_RUN, out.state);
    TEST_ASSERT_EQUAL_UINT16(1u, out.pwm_en);
    TEST_ASSERT_EQUAL_UINT16(0u, out.softstart_en);

    /* 正常停机泄放回 INIT。 */
    in.enable_cmd = 0u;
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_seq_step(&seq, &in, &out));
    TEST_ASSERT_EQUAL_UINT16(DPC_SEQ_STOP, out.state);
    TEST_ASSERT_EQUAL_UINT16(0u, out.pwm_en);
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_seq_step(&seq, &in, &out));
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_seq_step(&seq, &in, &out));
    TEST_ASSERT_EQUAL_UINT16(DPC_SEQ_INIT, out.state);

    /* 预充超时→FAULT→受限自动恢复 1 次→再次故障耗尽额度→手动清故障。 */
    in.enable_cmd        = 1u;
    in.precharge_ok      = 0u;
    in.softstart_done    = 0u;
    in.fault_recoverable = 1u;
    for (uint32_t i = 0u; i < 6u; ++i)
    {
        TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_seq_step(&seq, &in, &out));
    }
    TEST_ASSERT_EQUAL_UINT16(DPC_SEQ_FAULT, out.state);
    TEST_ASSERT_EQUAL_UINT16(1u, out.timeout_fault);
    TEST_ASSERT_EQUAL_UINT16(0u, out.pwm_en);

    /* 自动进入 RECOVERY，冷静 2 拍后重启并消耗 1 次重试额度。 */
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_seq_step(&seq, &in, &out));
    TEST_ASSERT_EQUAL_UINT16(DPC_SEQ_RECOVERY, out.state);
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_seq_step(&seq, &in, &out));
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_seq_step(&seq, &in, &out));
    TEST_ASSERT_EQUAL_UINT16(DPC_SEQ_SELF_TEST, out.state);
    TEST_ASSERT_EQUAL_UINT16(1u, out.retries_used);

    /* 运行中遇活动故障立即关断，且额度耗尽后停留在 FAULT。 */
    in.fault_active = 1u;
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_seq_step(&seq, &in, &out));
    TEST_ASSERT_EQUAL_UINT16(DPC_SEQ_FAULT, out.state);
    TEST_ASSERT_EQUAL_UINT16(0u, out.pwm_en);
    in.fault_active = 0u;
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_seq_step(&seq, &in, &out));
    TEST_ASSERT_EQUAL_UINT16(DPC_SEQ_FAULT, out.state);

    /* 停机后人工清故障回到 INIT。 */
    in.enable_cmd      = 0u;
    in.clear_fault_cmd = 1u;
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_seq_step(&seq, &in, &out));
    TEST_ASSERT_EQUAL_UINT16(DPC_SEQ_INIT, out.state);
    TEST_ASSERT_EQUAL_UINT16(0u, out.retries_used);
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_seq_reset(&seq));
}

static void test_scope_trigger_wrap_and_decimation(void)
{
    const dpc_f32_t           nan_v = DPC_TEST_NAN_F32;
    const dpc_scope_cfg_f32_t cfg   = {5.0f, 8u, 2u, 2u, 2u, 0u, DPC_SCOPE_TRIG_RISING, 0u};
    dpc_scope_cfg_f32_t       bad   = cfg;
    dpc_scope_f32_t           scope = {0};
    dpc_f32_t                 val   = 0.0f;

    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_scope_init_f32(NULL, &cfg));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_scope_init_f32(&scope, NULL));
    bad.trigger_level = nan_v;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_scope_init_f32(&scope, &bad));
    bad       = cfg;
    bad.depth = 3u;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_scope_init_f32(&scope, &bad));
    bad             = cfg;
    bad.pre_trigger = 8u;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_scope_init_f32(&scope, &bad));
    bad               = cfg;
    bad.channel_count = 5u;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_scope_init_f32(&scope, &bad));
    bad                 = cfg;
    bad.trigger_channel = 2u;
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_scope_init_f32(&scope, &bad));

    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_scope_arm_f32(NULL));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_STATE, dpc_scope_arm_f32(&scope));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_scope_push_f32(&scope, NULL));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_STATE, dpc_scope_push_f32(&scope, (const dpc_f32_t[2]){0.0f, 0.0f}));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_scope_read_f32(&scope, 0u, 0u, NULL));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_STATE, dpc_scope_read_f32(&scope, 0u, 0u, &val));

    /* 测试环形回绕 + 2 倍抽取 + 上升沿触发（depth=8, pre=2）。 */
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_scope_init_f32(&scope, &cfg));
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_scope_push_f32(&scope, (const dpc_f32_t[2]){1.0f, 2.0f}));
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_scope_arm_f32(&scope));

    /* 连续推送 10 个有效抽取点（共 20 拍）造成回绕，在第 11 个抽取点（值=6）触发上升沿，再采 5 点满帧。 */
    for (uint32_t k = 0u; k < 16u; ++k)
    {
        const dpc_f32_t ch0    = (k < 10u) ? ((dpc_f32_t)k * 0.4f) : ((dpc_f32_t)(k - 4u));
        const dpc_f32_t ch1    = -(dpc_f32_t)k;
        const dpc_f32_t s[2]   = {ch0, ch1};
        const dpc_f32_t dum[2] = {999.0f, -999.0f};
        /* 抽取=2：奇拍被丢弃，偶拍记录。 */
        TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_scope_push_f32(&scope, dum));
        TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_scope_push_f32(&scope, s));
    }
    TEST_ASSERT_EQUAL_UINT16(DPC_SCOPE_COMPLETE, scope.state);

    /* 校验时间顺序：index 0..7 对应 k=8, 9, 10(触发点 ch0=6.0), 11, 12, 13, 14, 15。 */
    for (uint32_t i = 0u; i < 8u; ++i)
    {
        const uint32_t  k        = 8u + i;
        const dpc_f32_t expected = (k < 10u) ? ((dpc_f32_t)k * 0.4f) : ((dpc_f32_t)(k - 4u));
        TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_scope_read_f32(&scope, i, 0u, &val));
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, expected, val);
        TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_scope_read_f32(&scope, i, 1u, &val));
        TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, -(dpc_f32_t)k, val);
    }
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_scope_read_f32(&scope, 8u, 0u, &val));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_RANGE, dpc_scope_read_f32(&scope, 0u, 2u, &val));

    /* 测试立即触发、下降沿触发与 NaN 拒绝。 */
    const dpc_scope_cfg_f32_t cfg_fall = {2.0f, 4u, 3u, 1u, 1u, 0u, DPC_SCOPE_TRIG_FALLING, 0u};
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_scope_init_f32(&scope, &cfg_fall));
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_scope_arm_f32(&scope));
    TEST_ASSERT_EQUAL_INT16(DPC_ERR_PARAM, dpc_scope_push_f32(&scope, &nan_v));
    const dpc_f32_t seq_f[4] = {4.0f, 3.5f, 3.0f, 1.5f};
    for (uint32_t i = 0u; i < 4u; ++i)
    {
        TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_scope_push_f32(&scope, &seq_f[i]));
    }
    TEST_ASSERT_EQUAL_UINT16(DPC_SCOPE_COMPLETE, scope.state);
    TEST_ASSERT_EQUAL_INT16(DPC_OK, dpc_scope_read_f32(&scope, 3u, 0u, &val));
    TEST_ASSERT_FLOAT_WITHIN(1.0e-5f, 1.5f, val);
}

static void test_v200_seq_and_scope_regressions(void)
{
    /* L3-08: RUN 稳态满 recovery_delay 清零 retries_used；
     * STOP->INIT 若 enable 仍高则要求先拉低再拉高。
     */
    dpc_seq_t           seq;
    const dpc_seq_cfg_t scfg = {2u, 10u, 10u, 3u, 4u, 2u, 0u};
    dpc_seq_in_t        sin  = {0};
    dpc_seq_out_t       sout;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_seq_init(&seq, &scfg));

    sin.enable_cmd        = 1u;
    sin.self_test_ok      = 1u;
    sin.precharge_ok      = 1u;
    sin.softstart_done    = 1u;
    sin.fault_recoverable = 1u;
    for (uint32_t k = 0u; k < 8u; ++k)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_seq_step(&seq, &sin, &sout));
    }
    TEST_ASSERT_EQUAL_UINT16(DPC_SEQ_RUN, sout.state);

    sin.fault_active = 1u;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_seq_step(&seq, &sin, &sout));
    TEST_ASSERT_EQUAL_UINT16(DPC_SEQ_FAULT, sout.state);
    sin.fault_active = 0u;
    for (uint32_t k = 0u; k < 12u; ++k)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_seq_step(&seq, &sin, &sout));
        if (sout.state == DPC_SEQ_RUN)
        {
            break;
        }
    }
    TEST_ASSERT_EQUAL_UINT16(DPC_SEQ_RUN, sout.state);
    TEST_ASSERT_EQUAL_UINT16(1u, sout.retries_used);
    for (uint32_t k = 0u; k < scfg.recovery_delay; ++k)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_seq_step(&seq, &sin, &sout));
    }
    TEST_ASSERT_EQUAL_UINT16(0u, sout.retries_used);

    sin.enable_cmd = 0u;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_seq_step(&seq, &sin, &sout));
    TEST_ASSERT_EQUAL_UINT16(DPC_SEQ_STOP, sout.state);
    sin.enable_cmd = 1u;
    for (uint32_t k = 0u; k < scfg.stop_ticks; ++k)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_seq_step(&seq, &sin, &sout));
    }
    TEST_ASSERT_EQUAL_UINT16(DPC_SEQ_INIT, sout.state);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_seq_step(&seq, &sin, &sout));
    TEST_ASSERT_EQUAL_UINT16(DPC_SEQ_INIT, sout.state);
    sin.enable_cmd = 0u;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_seq_step(&seq, &sin, &sout));
    sin.enable_cmd = 1u;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_seq_step(&seq, &sin, &sout));
    TEST_ASSERT_EQUAL_UINT16(DPC_SEQ_SELF_TEST, sout.state);

    /* L3-09: NaN 样本不破坏抽取相位；支持 force_trigger 与 abort */
    dpc_scope_f32_t           sc;
    const dpc_scope_cfg_f32_t cfg = {50.0f, 8u, 2u, 2u, 1u, 0u, DPC_SCOPE_TRIG_RISING, 0u};
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_scope_init_f32(&sc, &cfg));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_scope_arm_f32(&sc));
    dpc_f32_t v = 1.0f;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_scope_push_f32(&sc, &v));
    const dpc_f32_t bad = DPC_TEST_NAN_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_scope_push_f32(&sc, &bad));
    TEST_ASSERT_EQUAL_UINT32(1u, sc.decim_counter);
    v = 2.0f;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_scope_push_f32(&sc, &v));
    TEST_ASSERT_EQUAL_UINT32(1u, sc.filled);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_scope_force_trigger_f32(&sc));
    TEST_ASSERT_EQUAL_UINT16(DPC_SCOPE_TRIGGERED, sc.state);
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_scope_abort_f32(&sc));
    TEST_ASSERT_EQUAL_UINT16(DPC_SCOPE_IDLE, sc.state);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE, dpc_scope_force_trigger_f32(&sc));
}

int main(void)
{
    if (dpc_test_enable_fp_traps() != 0)
    {
        return 1;
    }
    UNITY_BEGIN();
    RUN_TEST(test_fsm_table_and_guards);
    RUN_TEST(test_ratediv_phase_stagger_and_guards);
    RUN_TEST(test_param_shadow_lockfree_protocol);
    RUN_TEST(test_seq_lifecycle_timeouts_and_recovery);
    RUN_TEST(test_scope_trigger_wrap_and_decimation);
    RUN_TEST(test_v200_seq_and_scope_regressions);
    return UNITY_END();
}
