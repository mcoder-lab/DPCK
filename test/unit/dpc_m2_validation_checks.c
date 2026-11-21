/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_m2_validation_checks.c
 *  @brief M2 L2 参数的短路分支矩阵（错误返回码/状态必须确定）。
 */
#include "dpc_m2_validation_checks.h"
#include "dpc_test_nonfinite_f32.h"
#include "dpck.h"

#define DPC_CHECK_BAD(type, state, init, good, member, value, expected)                                                \
    do                                                                                                                 \
    {                                                                                                                  \
        type trial   = (good);                                                                                         \
        trial.member = (value);                                                                                        \
        if (init(&(state), &trial) != (expected))                                                                      \
        {                                                                                                              \
            return __LINE__;                                                                                           \
        }                                                                                                              \
    }                                                                                                                  \
    while (0)

uint32_t dpc_test_m2_validation_matrix(void)
{
    const dpc_pr_cfg_f32_t       prgood    = {1.0e-4f, 0.4f, 3.0f, 314.15926536f, 20.0f, -4.0f, 4.0f};
    const dpc_notch_cfg_f32_t    notchgood = {1.0e-4f, 50.0f, 0.01f, 0.15f};
    const dpc_ato_cfg_f32_t      atogood   = {1.0e-4f, 100.0f, 3000.0f, 400.0f};
    const dpc_srf_pll_cfg_f32_t  srfgood   = {1.0e-4f, 90.0f, 2000.0f, 314.15926f, 251.32741f, 376.99112f};
    const dpc_sogi_pll_cfg_f32_t sogigood  = {srfgood, 1.41421356f, 0.003f};
    const dpc_smo_cfg_f32_t      smogood   = {srfgood, 0.3f, 0.00225f, 12.0f, 0.8f, 0.0006f, 0.12f, 1.8f, 0.38f, 100u};
    dpc_pr_f32_t                 pr;
    dpc_notch_f32_t              notch;
    dpc_ato_f32_t                ato;
    dpc_srf_pll_f32_t            srf;
    dpc_sogi_pll_f32_t           sogi;
    dpc_smo_f32_t                smo;

    /* dpc_pr_init_f32: every finite parameter, and representative limits. */
    DPC_CHECK_BAD(dpc_pr_cfg_f32_t, pr, dpc_pr_init_f32, prgood, ts, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_CHECK_BAD(dpc_pr_cfg_f32_t, pr, dpc_pr_init_f32, prgood, kp, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_CHECK_BAD(dpc_pr_cfg_f32_t, pr, dpc_pr_init_f32, prgood, kr, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_CHECK_BAD(dpc_pr_cfg_f32_t, pr, dpc_pr_init_f32, prgood, omega, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_CHECK_BAD(dpc_pr_cfg_f32_t, pr, dpc_pr_init_f32, prgood, bandwidth, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_CHECK_BAD(dpc_pr_cfg_f32_t, pr, dpc_pr_init_f32, prgood, out_min, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_CHECK_BAD(dpc_pr_cfg_f32_t, pr, dpc_pr_init_f32, prgood, out_max, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_CHECK_BAD(dpc_pr_cfg_f32_t, pr, dpc_pr_init_f32, prgood, ts, 0.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_pr_cfg_f32_t, pr, dpc_pr_init_f32, prgood, ts, 0.002f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_pr_cfg_f32_t, pr, dpc_pr_init_f32, prgood, kp, -0.1f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_pr_cfg_f32_t, pr, dpc_pr_init_f32, prgood, kp, 1000001.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_pr_cfg_f32_t, pr, dpc_pr_init_f32, prgood, kr, -0.1f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_pr_cfg_f32_t, pr, dpc_pr_init_f32, prgood, kr, 1000001.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_pr_cfg_f32_t, pr, dpc_pr_init_f32, prgood, omega, 0.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_pr_cfg_f32_t, pr, dpc_pr_init_f32, prgood, omega, 50001.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_pr_cfg_f32_t, pr, dpc_pr_init_f32, prgood, bandwidth, 0.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_pr_cfg_f32_t, pr, dpc_pr_init_f32, prgood, bandwidth, 400.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_pr_cfg_f32_t, pr, dpc_pr_init_f32, prgood, out_min, 4.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_pr_cfg_f32_t, pr, dpc_pr_init_f32, prgood, out_max, -4.0f, DPC_ERR_RANGE);

    /* dpc_notch_init_f32: every finite parameter, and representative limits. */
    DPC_CHECK_BAD(dpc_notch_cfg_f32_t, notch, dpc_notch_init_f32, notchgood, ts, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_CHECK_BAD(dpc_notch_cfg_f32_t, notch, dpc_notch_init_f32, notchgood, f_center, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_CHECK_BAD(dpc_notch_cfg_f32_t, notch, dpc_notch_init_f32, notchgood, zero_damping, DPC_TEST_NAN_F32,
                  DPC_ERR_PARAM);
    DPC_CHECK_BAD(dpc_notch_cfg_f32_t, notch, dpc_notch_init_f32, notchgood, pole_damping, DPC_TEST_NAN_F32,
                  DPC_ERR_PARAM);
    DPC_CHECK_BAD(dpc_notch_cfg_f32_t, notch, dpc_notch_init_f32, notchgood, ts, 0.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_notch_cfg_f32_t, notch, dpc_notch_init_f32, notchgood, ts, 0.002f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_notch_cfg_f32_t, notch, dpc_notch_init_f32, notchgood, f_center, 0.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_notch_cfg_f32_t, notch, dpc_notch_init_f32, notchgood, f_center, 20001.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_notch_cfg_f32_t, notch, dpc_notch_init_f32, notchgood, zero_damping, -0.1f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_notch_cfg_f32_t, notch, dpc_notch_init_f32, notchgood, zero_damping, 0.15f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_notch_cfg_f32_t, notch, dpc_notch_init_f32, notchgood, pole_damping, 0.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_notch_cfg_f32_t, notch, dpc_notch_init_f32, notchgood, pole_damping, 1.1f, DPC_ERR_RANGE);

    /* dpc_ato_init_f32: every finite parameter, and representative limits. */
    DPC_CHECK_BAD(dpc_ato_cfg_f32_t, ato, dpc_ato_init_f32, atogood, ts, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_CHECK_BAD(dpc_ato_cfg_f32_t, ato, dpc_ato_init_f32, atogood, kp, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_CHECK_BAD(dpc_ato_cfg_f32_t, ato, dpc_ato_init_f32, atogood, ki, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_CHECK_BAD(dpc_ato_cfg_f32_t, ato, dpc_ato_init_f32, atogood, speed_limit, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_CHECK_BAD(dpc_ato_cfg_f32_t, ato, dpc_ato_init_f32, atogood, ts, 0.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_ato_cfg_f32_t, ato, dpc_ato_init_f32, atogood, ts, 0.002f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_ato_cfg_f32_t, ato, dpc_ato_init_f32, atogood, kp, -1.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_ato_cfg_f32_t, ato, dpc_ato_init_f32, atogood, kp, 100001.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_ato_cfg_f32_t, ato, dpc_ato_init_f32, atogood, ki, -1.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_ato_cfg_f32_t, ato, dpc_ato_init_f32, atogood, ki, 1000001.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_ato_cfg_f32_t, ato, dpc_ato_init_f32, atogood, speed_limit, 0.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_ato_cfg_f32_t, ato, dpc_ato_init_f32, atogood, speed_limit, 100001.0f, DPC_ERR_RANGE);

    /* dpc_srf_pll_init_f32: every finite parameter, and representative limits. */
    DPC_CHECK_BAD(dpc_srf_pll_cfg_f32_t, srf, dpc_srf_pll_init_f32, srfgood, ts, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_CHECK_BAD(dpc_srf_pll_cfg_f32_t, srf, dpc_srf_pll_init_f32, srfgood, kp, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_CHECK_BAD(dpc_srf_pll_cfg_f32_t, srf, dpc_srf_pll_init_f32, srfgood, ki, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_CHECK_BAD(dpc_srf_pll_cfg_f32_t, srf, dpc_srf_pll_init_f32, srfgood, omega_nom, DPC_TEST_NAN_F32,
                  DPC_ERR_PARAM);
    DPC_CHECK_BAD(dpc_srf_pll_cfg_f32_t, srf, dpc_srf_pll_init_f32, srfgood, omega_min, DPC_TEST_NAN_F32,
                  DPC_ERR_PARAM);
    DPC_CHECK_BAD(dpc_srf_pll_cfg_f32_t, srf, dpc_srf_pll_init_f32, srfgood, omega_max, DPC_TEST_NAN_F32,
                  DPC_ERR_PARAM);
    DPC_CHECK_BAD(dpc_srf_pll_cfg_f32_t, srf, dpc_srf_pll_init_f32, srfgood, ts, 0.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_srf_pll_cfg_f32_t, srf, dpc_srf_pll_init_f32, srfgood, ts, 0.002f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_srf_pll_cfg_f32_t, srf, dpc_srf_pll_init_f32, srfgood, kp, -1.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_srf_pll_cfg_f32_t, srf, dpc_srf_pll_init_f32, srfgood, kp, 100001.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_srf_pll_cfg_f32_t, srf, dpc_srf_pll_init_f32, srfgood, ki, -1.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_srf_pll_cfg_f32_t, srf, dpc_srf_pll_init_f32, srfgood, ki, 1000001.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_srf_pll_cfg_f32_t, srf, dpc_srf_pll_init_f32, srfgood, omega_min, 0.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_srf_pll_cfg_f32_t, srf, dpc_srf_pll_init_f32, srfgood, omega_nom, 200.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_srf_pll_cfg_f32_t, srf, dpc_srf_pll_init_f32, srfgood, omega_nom, 400.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_srf_pll_cfg_f32_t, srf, dpc_srf_pll_init_f32, srfgood, omega_max, 1001.0f, DPC_ERR_RANGE);

    /* dpc_sogi_pll_init_f32: every finite parameter, and representative limits. */
    DPC_CHECK_BAD(dpc_sogi_pll_cfg_f32_t, sogi, dpc_sogi_pll_init_f32, sogigood, k, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_CHECK_BAD(dpc_sogi_pll_cfg_f32_t, sogi, dpc_sogi_pll_init_f32, sogigood, input_scale, DPC_TEST_NAN_F32,
                  DPC_ERR_PARAM);
    DPC_CHECK_BAD(dpc_sogi_pll_cfg_f32_t, sogi, dpc_sogi_pll_init_f32, sogigood, k, 0.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_sogi_pll_cfg_f32_t, sogi, dpc_sogi_pll_init_f32, sogigood, k, 3.1f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_sogi_pll_cfg_f32_t, sogi, dpc_sogi_pll_init_f32, sogigood, input_scale, 0.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_sogi_pll_cfg_f32_t, sogi, dpc_sogi_pll_init_f32, sogigood, input_scale, 1000001.0f,
                  DPC_ERR_RANGE);

    /* dpc_smo_init_f32: every finite parameter, and representative limits. */
    DPC_CHECK_BAD(dpc_smo_cfg_f32_t, smo, dpc_smo_init_f32, smogood, rs, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_CHECK_BAD(dpc_smo_cfg_f32_t, smo, dpc_smo_init_f32, smogood, ls, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_CHECK_BAD(dpc_smo_cfg_f32_t, smo, dpc_smo_init_f32, smogood, slide_gain, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_CHECK_BAD(dpc_smo_cfg_f32_t, smo, dpc_smo_init_f32, smogood, boundary, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_CHECK_BAD(dpc_smo_cfg_f32_t, smo, dpc_smo_init_f32, smogood, emf_tau, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_CHECK_BAD(dpc_smo_cfg_f32_t, smo, dpc_smo_init_f32, smogood, emf_scale, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_CHECK_BAD(dpc_smo_cfg_f32_t, smo, dpc_smo_init_f32, smogood, emf_min, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_CHECK_BAD(dpc_smo_cfg_f32_t, smo, dpc_smo_init_f32, smogood, q_tolerance, DPC_TEST_NAN_F32, DPC_ERR_PARAM);
    DPC_CHECK_BAD(dpc_smo_cfg_f32_t, smo, dpc_smo_init_f32, smogood, rs, 0.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_smo_cfg_f32_t, smo, dpc_smo_init_f32, smogood, rs, 101.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_smo_cfg_f32_t, smo, dpc_smo_init_f32, smogood, ls, 0.000001f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_smo_cfg_f32_t, smo, dpc_smo_init_f32, smogood, ls, 0.2f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_smo_cfg_f32_t, smo, dpc_smo_init_f32, smogood, slide_gain, 0.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_smo_cfg_f32_t, smo, dpc_smo_init_f32, smogood, slide_gain, 101.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_smo_cfg_f32_t, smo, dpc_smo_init_f32, smogood, boundary, 0.00001f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_smo_cfg_f32_t, smo, dpc_smo_init_f32, smogood, boundary, 101.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_smo_cfg_f32_t, smo, dpc_smo_init_f32, smogood, emf_tau, 0.000001f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_smo_cfg_f32_t, smo, dpc_smo_init_f32, smogood, emf_tau, 0.101f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_smo_cfg_f32_t, smo, dpc_smo_init_f32, smogood, emf_scale, 0.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_smo_cfg_f32_t, smo, dpc_smo_init_f32, smogood, emf_scale, 101.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_smo_cfg_f32_t, smo, dpc_smo_init_f32, smogood, emf_min, 0.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_smo_cfg_f32_t, smo, dpc_smo_init_f32, smogood, emf_min, 101.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_smo_cfg_f32_t, smo, dpc_smo_init_f32, smogood, q_tolerance, 0.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_smo_cfg_f32_t, smo, dpc_smo_init_f32, smogood, q_tolerance, 1.0f, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_smo_cfg_f32_t, smo, dpc_smo_init_f32, smogood, confirm_ticks, 0u, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_smo_cfg_f32_t, smo, dpc_smo_init_f32, smogood, confirm_ticks, 10001u, DPC_ERR_RANGE);
    DPC_CHECK_BAD(dpc_smo_cfg_f32_t, smo, dpc_smo_init_f32, smogood, emf_tau, 0.01f, DPC_ERR_RANGE);

    /* Euler pole, SOGI sample Nyquist, and notch physical frequency constraints. */
    dpc_smo_cfg_f32_t too_stiff = smogood;
    too_stiff.pll.ts            = 0.001f;
    if (dpc_smo_init_f32(&smo, &too_stiff) != DPC_ERR_RANGE)
    {
        return __LINE__;
    }
    dpc_sogi_pll_cfg_f32_t too_slow = sogigood;
    too_slow.srf.ts                 = 0.001f;
    too_slow.srf.omega_nom          = 600.0f;
    too_slow.srf.omega_min          = 500.0f;
    too_slow.srf.omega_max          = 800.0f;
    if (dpc_sogi_pll_init_f32(&sogi, &too_slow) != DPC_ERR_RANGE)
    {
        return __LINE__;
    }
    dpc_notch_cfg_f32_t too_fast = notchgood;
    too_fast.ts                  = 0.001f;
    too_fast.f_center            = 300.0f;
    if (dpc_notch_init_f32(&notch, &too_fast) != DPC_ERR_RANGE)
    {
        return __LINE__;
    }
    return 0u;
}
