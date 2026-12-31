/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_module_smoke.c
 *  @brief 按 Kconfig 选中模块执行独立编译与最小数值烟测；不能替代 D8 黄金向量。
 */
#include "L0/core/dpc_config.h"
#include <string.h>
#if DPC_CFG_MOD_CONST
#include "L1/math/dpc_const_f32.h"
#endif
#if DPC_CFG_MOD_FASTMATH
#include "L1/math/dpc_fastmath_f32.h"
#endif
#if DPC_CFG_MOD_POLY
#include "L1/math/dpc_poly_f32.h"
#endif
#if DPC_CFG_MOD_INTERP2D
#include "L1/math/dpc_interp2d_f32.h"
#endif
#if DPC_CFG_MOD_MATRIX
#include "L1/math/dpc_matrix_f32.h"
#endif
#if DPC_CFG_MOD_STAT
#include "L1/math/dpc_stat_f32.h"
#endif

#if DPC_CFG_MOD_BASIC
#include "L1/math/dpc_basic_f32.h"
#endif
#if DPC_CFG_MOD_ANGLE
#include "L1/math/dpc_angle_f32.h"
#endif
#if DPC_CFG_MOD_TRIG
#include "L1/math/dpc_trig_f32.h"
#endif
#if DPC_CFG_MOD_INTERP1D
#include "L1/math/dpc_interp1d_f32.h"
#endif
#if DPC_CFG_MOD_HPF1
#include "L1/dsp/dpc_hpf1_f32.h"
#endif
#if DPC_CFG_MOD_MAVG
#include "L1/dsp/dpc_mavg_f32.h"
#endif
#if DPC_CFG_MOD_INTEGRATOR
#include "L1/dsp/dpc_integrator_f32.h"
#endif
#if DPC_CFG_MOD_MEDIAN
#include "L1/dsp/dpc_median_f32.h"
#endif
#if DPC_CFG_MOD_DIFF
#include "L1/dsp/dpc_diff_f32.h"
#endif
#if DPC_CFG_MOD_GOERTZEL
#include "L1/dsp/dpc_goertzel_f32.h"
#endif
#if DPC_CFG_MOD_SYMCOMP
#include "L1/dsp/dpc_symcomp_f32.h"
#endif
#if DPC_CFG_MOD_FIR
#include "L1/dsp/dpc_fir_f32.h"
#endif
#if DPC_CFG_MOD_SDFT
#include "L1/dsp/dpc_sdft_f32.h"
#endif
#if DPC_CFG_MOD_KALMAN1
#include "L1/dsp/dpc_kalman1_f32.h"
#endif
#if DPC_CFG_MOD_GLITCH_MAVG
#include "L1/dsp/dpc_glitch_mavg_f32.h"
#endif
#if DPC_CFG_MOD_LPF1
#include "L1/dsp/dpc_lpf1_f32.h"
#endif
#if DPC_CFG_MOD_BIQUAD
#include "L1/dsp/dpc_biquad_f32.h"
#endif
#if DPC_CFG_MOD_TRANSFORM
#include "L1/dsp/dpc_transform_f32.h"
#endif
#if DPC_CFG_MOD_PID
#include "L2/ctrl/controller/dpc_pid_f32.h"
#endif
#if DPC_CFG_MOD_GAINSCHED
#include "L2/ctrl/controller/dpc_gainsched_f32.h"
#endif
#if DPC_CFG_MOD_FF
#include "L2/ctrl/controller/dpc_ff_f32.h"
#endif
#if DPC_CFG_MOD_ADRC
#include "L2/ctrl/controller/dpc_adrc_f32.h"
#endif
#if DPC_CFG_MOD_REPETITIVE
#include "L2/ctrl/controller/dpc_repetitive_f32.h"
#endif
#if DPC_CFG_MOD_DEADBEAT
#include "L2/ctrl/controller/dpc_deadbeat_f32.h"
#endif
#if DPC_CFG_MOD_SMC
#include "L2/ctrl/controller/dpc_smc_f32.h"
#endif
#if DPC_CFG_MOD_SINEGEN
#include "L2/ctrl/ref/dpc_sinegen_f32.h"
#endif
#if DPC_CFG_MOD_SCURVE
#include "L2/ctrl/ref/dpc_scurve_f32.h"
#endif
#if DPC_CFG_MOD_PI
#include "L2/ctrl/controller/dpc_pi_f32.h"
#endif
#if DPC_CFG_MOD_2P2Z
#include "L2/ctrl/controller/dpc_2p2z_f32.h"
#endif
#if DPC_CFG_MOD_3P3Z
#include "L2/ctrl/controller/dpc_3p3z_f32.h"
#endif
#if DPC_CFG_MOD_PR
#include "L2/ctrl/controller/dpc_pr_f32.h"
#endif
#if DPC_CFG_MOD_NOTCH
#include "L2/ctrl/controller/dpc_notch_f32.h"
#endif
#if DPC_CFG_MOD_SOGI
#include "L2/ctrl/observer/dpc_sogi_f32.h"
#endif
#if DPC_CFG_MOD_DSOGI_PLL
#include "L2/ctrl/observer/dpc_dsogi_pll_f32.h"
#endif
#if DPC_CFG_MOD_FREQMEAS
#include "L2/ctrl/observer/dpc_freqmeas_f32.h"
#endif
#if DPC_CFG_MOD_DOB
#include "L2/ctrl/observer/dpc_dob_f32.h"
#endif
#if DPC_CFG_MOD_DDSRF_PLL
#include "L2/ctrl/observer/dpc_ddsrf_pll_f32.h"
#endif
#if DPC_CFG_MOD_SOGI_FLL
#include "L2/ctrl/observer/dpc_sogi_fll_f32.h"
#endif
#if DPC_CFG_MOD_EKF
#include "L2/ctrl/observer/dpc_ekf_f32.h"
#endif
#if DPC_CFG_MOD_LUENBERGER
#include "L2/ctrl/observer/dpc_luenberger_f32.h"
#endif
#if DPC_CFG_MOD_RELAY_TUNE
#include "L2/ctrl/observer/dpc_relay_tune_f32.h"
#endif
#if DPC_CFG_MOD_SRF_PLL
#include "L2/ctrl/observer/dpc_srf_pll_f32.h"
#endif
#if DPC_CFG_MOD_SOGI_PLL
#include "L2/ctrl/observer/dpc_sogi_pll_f32.h"
#endif
#if DPC_CFG_MOD_ATO
#include "L2/ctrl/observer/dpc_ato_f32.h"
#endif
#if DPC_CFG_MOD_SMO
#include "L2/ctrl/observer/dpc_smo_f32.h"
#endif
#if DPC_CFG_MOD_FLUX
#include "L2/ctrl/observer/dpc_flux_f32.h"
#endif
#if DPC_CFG_MOD_FRA
#include "L2/ctrl/observer/dpc_fra_f32.h"
#endif
#if DPC_CFG_MOD_RAMP
#include "L2/ctrl/ref/dpc_ramp_f32.h"
#endif
#if DPC_CFG_MOD_SOFTSTART
#include "L2/ctrl/ref/dpc_softstart_f32.h"
#endif
#if DPC_CFG_MOD_ADC_CAL
#include "L2/pe/measure/dpc_adc_cal_f32.h"
#endif
#if DPC_CFG_MOD_RMS
#include "L2/pe/measure/dpc_rms_f32.h"
#endif
#if DPC_CFG_MOD_POWER
#include "L2/pe/measure/dpc_power_f32.h"
#endif
#if DPC_CFG_MOD_ZCD
#include "L2/pe/measure/dpc_zcd_f32.h"
#endif
#if DPC_CFG_MOD_SVPWM
#include "L2/pe/modulation/dpc_svpwm_f32.h"
#endif
#if DPC_CFG_MOD_DEADTIME_COMP
#include "L2/pe/modulation/dpc_deadtime_comp_f32.h"
#endif
#if DPC_CFG_MOD_PHASE_SHIFT
#include "L2/pe/modulation/dpc_phase_shift_f32.h"
#endif
#if DPC_CFG_MOD_PHASE_SHIFT_EPS
#include "L2/pe/modulation/dpc_phase_shift_eps_f32.h"
#endif
#if DPC_CFG_MOD_PFM
#include "L2/pe/modulation/dpc_pfm_f32.h"
#endif
#if DPC_CFG_MOD_INTERLEAVE
#include "L2/pe/modulation/dpc_interleave_f32.h"
#endif
#if DPC_CFG_MOD_BURST
#include "L2/pe/modulation/dpc_burst_f32.h"
#endif
#if DPC_CFG_MOD_SPWM
#include "L2/pe/modulation/dpc_spwm_f32.h"
#endif
#if DPC_CFG_MOD_MINPULSE
#include "L2/pe/modulation/dpc_minpulse_f32.h"
#endif
#if DPC_CFG_MOD_DPWM
#include "L2/pe/modulation/dpc_dpwm_f32.h"
#endif
#if DPC_CFG_MOD_THI
#include "L2/pe/modulation/dpc_thi_f32.h"
#endif
#if DPC_CFG_MOD_OVERMOD
#include "L2/pe/modulation/dpc_overmod_f32.h"
#endif
#if DPC_CFG_MOD_DITHER
#include "L2/pe/modulation/dpc_dither_f32.h"
#endif
#if DPC_CFG_MOD_QMATH
#include "L1/math/dpc_qmath.h"
#endif
#if DPC_CFG_MOD_PI_Q31
#include "L2/ctrl/controller/dpc_pi_q31.h"
#endif
#if DPC_CFG_MOD_SVPWM_Q15
#include "L2/pe/modulation/dpc_svpwm_q15.h"
#endif
#if DPC_CFG_MOD_NTC
#include "L2/pe/measure/dpc_ntc_f32.h"
#endif
#if DPC_CFG_MOD_ENERGY
#include "L2/pe/measure/dpc_energy_f32.h"
#endif
#if DPC_CFG_MOD_THD
#include "L2/pe/measure/dpc_thd_f32.h"
#endif
#if DPC_CFG_MOD_I2T
#include "L2/pe/protect/dpc_i2t_f32.h"
#endif
#if DPC_CFG_MOD_DERATE
#include "L2/pe/protect/dpc_derate_f32.h"
#endif
#if DPC_CFG_MOD_PLAUSIBILITY
#include "L2/pe/protect/dpc_plausibility_f32.h"
#endif
#if DPC_CFG_MOD_THRESH
#include "L2/pe/protect/dpc_thresh_f32.h"
#endif
#if DPC_CFG_MOD_FAULT
#include "L2/pe/protect/dpc_fault.h"
#endif

/* 这些仅为独立配置烟测。复杂模块完整行为由原有 M 系列测试与后续 B 批次覆盖。 */
#if DPC_CFG_MOD_CONST || DPC_CFG_MOD_FASTMATH || DPC_CFG_MOD_POLY || DPC_CFG_MOD_INTERP2D || \
    DPC_CFG_MOD_MATRIX || DPC_CFG_MOD_STAT || DPC_CFG_MOD_BASIC || DPC_CFG_MOD_ANGLE || \
    DPC_CFG_MOD_TRIG || DPC_CFG_MOD_INTERP1D || DPC_CFG_MOD_LPF1 || \
    DPC_CFG_MOD_HPF1 || DPC_CFG_MOD_MAVG || DPC_CFG_MOD_INTEGRATOR || DPC_CFG_MOD_MEDIAN || \
    DPC_CFG_MOD_DIFF || DPC_CFG_MOD_GOERTZEL || DPC_CFG_MOD_SYMCOMP || DPC_CFG_MOD_FIR || \
    DPC_CFG_MOD_SDFT || DPC_CFG_MOD_KALMAN1 || DPC_CFG_MOD_GLITCH_MAVG || \
    DPC_CFG_MOD_BIQUAD || DPC_CFG_MOD_TRANSFORM || DPC_CFG_MOD_PI || DPC_CFG_MOD_RAMP || \
    DPC_CFG_MOD_ADC_CAL || DPC_CFG_MOD_RMS || DPC_CFG_MOD_POWER || DPC_CFG_MOD_INTERLEAVE || \
    DPC_CFG_MOD_PHASE_SHIFT_EPS || DPC_CFG_MOD_PID || DPC_CFG_MOD_GAINSCHED || \
    DPC_CFG_MOD_FF || DPC_CFG_MOD_ADRC || DPC_CFG_MOD_REPETITIVE || DPC_CFG_MOD_DEADBEAT || \
    DPC_CFG_MOD_SMC || DPC_CFG_MOD_SINEGEN || DPC_CFG_MOD_SCURVE || \
    DPC_CFG_MOD_NTC || DPC_CFG_MOD_ENERGY || DPC_CFG_MOD_DERATE || \
    DPC_CFG_MOD_SPWM || DPC_CFG_MOD_MINPULSE || DPC_CFG_MOD_DPWM || \
    DPC_CFG_MOD_THI || DPC_CFG_MOD_OVERMOD || DPC_CFG_MOD_DITHER
static int dpc_probe_near(dpc_f32_t actual, dpc_f32_t expected, dpc_f32_t tol)
{
    return (actual > expected - tol && actual < expected + tol) ? 0 : 1;
}

#endif

#if DPC_CFG_MOD_CONST
static int dpc_probe_mod_const(void)
{
    return dpc_probe_near(DPC_PI_F32, 3.14159265f, 0.0001f);
}
#endif

#if DPC_CFG_MOD_FASTMATH
static int dpc_probe_mod_fastmath(void)
{
    dpc_f32_t length = 0.0f;
    return (dpc_fastmath_hypot_f32(3.0f, 4.0f, &length) == DPC_OK) ?
           dpc_probe_near(length, 5.0f, 0.0001f) : 1;
}
#endif

#if DPC_CFG_MOD_POLY
static int dpc_probe_mod_poly(void)
{
    const dpc_f32_t coeff[3] = {1.0f, 2.0f, 3.0f};
    dpc_poly_f32_t poly;
    dpc_f32_t value = 0.0f;
    if (dpc_poly_init_f32(&poly, coeff, 3u) != DPC_OK)
    {
        return 1;
    }
    return (dpc_poly_eval_f32(&poly, 2.0f, &value) == DPC_OK) ?
           dpc_probe_near(value, 17.0f, 0.0001f) : 1;
}
#endif

#if DPC_CFG_MOD_INTERP2D
static int dpc_probe_mod_interp2d(void)
{
    const dpc_f32_t values[4] = {0.0f, 1.0f, 2.0f, 3.0f};
    dpc_interp2d_f32_t table;
    if (dpc_interp2d_init_f32(&table, values, 2u, 2u, 0.0f, 1.0f, 0.0f, 1.0f) != DPC_OK)
    {
        return 1;
    }
    return dpc_probe_near(dpc_interp2d_run_f32(&table, 0.5f, 0.5f), 1.5f, 0.0001f);
}
#endif

#if DPC_CFG_MOD_MATRIX
static int dpc_probe_mod_matrix(void)
{
    const dpc_f32_t identity[4] = {1.0f, 0.0f, 0.0f, 1.0f};
    dpc_matrix_f32_t a;
    dpc_matrix_f32_t out;
    if (dpc_matrix_init_f32(&a, identity, 2u) != DPC_OK ||
        dpc_matrix_mul_f32(&a, &a, &out) != DPC_OK)
    {
        return 1;
    }
    return dpc_probe_near(out.values[3], 1.0f, 0.0001f);
}
#endif

#if DPC_CFG_MOD_STAT
static int dpc_probe_mod_stat(void)
{
    dpc_stat_f32_t stat;
    dpc_f32_t variance = 0.0f;
    if ((dpc_stat_init_f32(&stat) != DPC_OK) ||
        (dpc_stat_update_f32(&stat, 1.0f) != DPC_OK) ||
        (dpc_stat_update_f32(&stat, 3.0f) != DPC_OK) ||
        (dpc_stat_variance_f32(&stat, &variance) != DPC_OK))
    {
        return 1;
    }
    return dpc_probe_near(variance, 1.0f, 0.0001f);
}
#endif

#if DPC_CFG_MOD_BASIC
static int dpc_probe_mod_basic(void)
{
    return dpc_probe_near(dpc_clamp_f32(2.0f, -1.0f, 1.0f), 1.0f, 0.00001f);
}
#endif

#if DPC_CFG_MOD_ANGLE
static int dpc_probe_mod_angle(void)
{
    return dpc_probe_near(dpc_angle_diff_f32(0.1f, 6.2f), 0.1831853f, 0.0001f);
}
#endif

#if DPC_CFG_MOD_TRIG
static int dpc_probe_mod_trig(void)
{
    dpc_sincos_f32_t result;
    dpc_trig_sincos_f32(0.0f, &result);
    return dpc_probe_near(result.sin, 0.0f, 0.0002f) +
           dpc_probe_near(result.cos, 1.0f, 0.0002f);
}
#endif

#if DPC_CFG_MOD_INTERP1D
static int dpc_probe_mod_interp1d(void)
{
    const dpc_f32_t points[3] = {0.0f, 2.0f, 4.0f};
    dpc_interp1d_f32_t table;
    if (dpc_interp1d_init_f32(&table, points, 3u, 0.0f, 1.0f) != DPC_OK)
    {
        return 1;
    }
    return dpc_probe_near(dpc_interp1d_run_f32(&table, 1.5f), 3.0f, 0.0001f);
}
#endif


#if DPC_CFG_MOD_HPF1
static int dpc_probe_mod_hpf1(void)
{
    dpc_hpf1_f32_t filter;
    if (dpc_hpf1_init_f32(&filter, 1.0f, 1.0f, DPC_HPF1_BE) != DPC_OK)
    {
        return 1;
    }
    return dpc_probe_near(dpc_hpf1_run_f32(&filter, 1.0f), 0.5f, 0.0001f);
}
#endif
#if DPC_CFG_MOD_MAVG
static int dpc_probe_mod_mavg(void)
{
    dpc_mavg_f32_t filter;
    dpc_f32_t value = 0.0f;
    if ((dpc_mavg_init_f32(&filter, 2u) != DPC_OK) ||
        (dpc_mavg_run_f32(&filter, 1.0f, &value) != DPC_OK) ||
        (dpc_mavg_run_f32(&filter, 3.0f, &value) != DPC_OK))
    {
        return 1;
    }
    return dpc_probe_near(value, 2.0f, 0.0001f);
}
#endif
#if DPC_CFG_MOD_INTEGRATOR
static int dpc_probe_mod_integrator(void)
{
    dpc_integrator_f32_t filter;
    if (dpc_integrator_init_f32(&filter, 0.1f, -1.0f, 1.0f,
                                 DPC_INTEGRATOR_EULER, DPC_INTEGRATOR_SAT) != DPC_OK)
    {
        return 1;
    }
    return dpc_probe_near(dpc_integrator_run_f32(&filter, 1.0f), 0.1f, 0.0001f);
}
#endif
#if DPC_CFG_MOD_MEDIAN
static int dpc_probe_mod_median(void)
{
    dpc_median_f32_t filter;
    dpc_f32_t value = 0.0f;
    if ((dpc_median_init_f32(&filter, 3u) != DPC_OK) ||
        (dpc_median_run_f32(&filter, 1.0f, &value) != DPC_OK) ||
        (dpc_median_run_f32(&filter, 100.0f, &value) != DPC_OK) ||
        (dpc_median_run_f32(&filter, 2.0f, &value) != DPC_OK))
    {
        return 1;
    }
    return dpc_probe_near(value, 2.0f, 0.0001f);
}
#endif
#if DPC_CFG_MOD_DIFF
static int dpc_probe_mod_diff(void)
{
    dpc_diff_f32_t filter;
    if (dpc_diff_init_f32(&filter, 0.1f, 0.1f) != DPC_OK)
    {
        return 1;
    }
    return dpc_probe_near(dpc_diff_run_f32(&filter, 1.0f), 5.0f, 0.0002f);
}
#endif
#if DPC_CFG_MOD_GOERTZEL
static int dpc_probe_mod_goertzel(void)
{
    dpc_goertzel_f32_t dsp;
    dpc_f32_t re = 0.0f;
    dpc_f32_t im = 0.0f;
    if (dpc_goertzel_init_f32(&dsp, 8u, 0u) != DPC_OK)
    {
        return 1;
    }
    for (uint16_t i = 0u; i < 8u; ++i)
    {
        if (dpc_goertzel_push_f32(&dsp, 1.0f) != DPC_OK)
        {
            return 1;
        }
    }
    return (dpc_goertzel_result_f32(&dsp, &re, &im) == DPC_OK) ?
           dpc_probe_near(re, 8.0f, 0.0005f) : 1;
}
#endif
#if DPC_CFG_MOD_SYMCOMP
static int dpc_probe_mod_symcomp(void)
{
    const dpc_symcomp_complex_f32_t a = {1.0f, 0.0f};
    dpc_symcomp_f32_t result;
    if (dpc_symcomp_run_f32(&a, &a, &a, &result) != DPC_OK)
    {
        return 1;
    }
    return dpc_probe_near(result.zero.re, 1.0f, 0.0001f) +
           dpc_probe_near(result.positive.re, 0.0f, 0.0001f);
}
#endif
#if DPC_CFG_MOD_FIR
static int dpc_probe_mod_fir(void)
{
    const dpc_f32_t taps[2] = {0.5f, 0.5f};
    dpc_fir_f32_t filter;
    dpc_f32_t result = 0.0f;
    if ((dpc_fir_init_f32(&filter, taps, 2u) != DPC_OK) ||
        (dpc_fir_run_f32(&filter, 1.0f, &result) != DPC_OK) ||
        (dpc_fir_run_f32(&filter, 3.0f, &result) != DPC_OK))
    {
        return 1;
    }
    return dpc_probe_near(result, 2.0f, 0.0001f);
}
#endif
#if DPC_CFG_MOD_SDFT
static int dpc_probe_mod_sdft(void)
{
    dpc_sdft_f32_t dsp;
    if (dpc_sdft_init_f32(&dsp, 8u, 0u) != DPC_OK)
    {
        return 1;
    }
    for (uint16_t i = 0u; i < 8u; ++i)
    {
        if (dpc_sdft_push_f32(&dsp, 1.0f) != DPC_OK)
        {
            return 1;
        }
    }
    return dpc_probe_near(dsp.real, 8.0f, 0.001f);
}
#endif
#if DPC_CFG_MOD_KALMAN1
static int dpc_probe_mod_kalman1(void)
{
    dpc_kalman1_f32_t filter;
    dpc_f32_t result = 0.0f;
    if ((dpc_kalman1_init_f32(&filter, 0.0f, 1.0f, 0.0f, 1.0f) != DPC_OK) ||
        (dpc_kalman1_run_f32(&filter, 2.0f, &result) != DPC_OK))
    {
        return 1;
    }
    return dpc_probe_near(result, 1.0f, 0.0001f);
}
#endif
#if DPC_CFG_MOD_GLITCH_MAVG
static int dpc_probe_mod_glitch_mavg(void)
{
    dpc_glitch_mavg_f32_t filter;
    dpc_f32_t             result = 0.0f;
    if ((dpc_glitch_mavg_init_f32(&filter, 4u) != DPC_OK) ||
        (dpc_glitch_mavg_run_f32(&filter, 10.0f, &result) != DPC_OK) ||
        (dpc_glitch_mavg_run_f32(&filter, 100.0f, &result) != DPC_OK))
    {
        return 1;
    }
    return dpc_probe_near(result, 10.0f, 0.0001f);
}
#endif

#if DPC_CFG_MOD_LPF1
static int dpc_probe_mod_lpf1(void)
{
    dpc_lpf1_f32_t filter;
    if (dpc_lpf1_init_f32(&filter, 0.1f, 0.1f) != DPC_OK)
    {
        return 1;
    }
    return dpc_probe_near(dpc_lpf1_run_f32(&filter, 1.0f), 0.5f, 0.0001f);
}
#endif

#if DPC_CFG_MOD_BIQUAD
static int dpc_probe_mod_biquad(void)
{
    const dpc_biquad_cfg_f32_t cfg = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    dpc_biquad_f32_t filter;
    if (dpc_biquad_init_f32(&filter, &cfg) != DPC_OK)
    {
        return 1;
    }
    return dpc_probe_near(dpc_biquad_run_f32(&filter, 3.0f), 3.0f, 0.0001f);
}
#endif

#if DPC_CFG_MOD_TRANSFORM
static int dpc_probe_mod_transform(void)
{
    const dpc_abc_f32_t abc = {1.0f, -0.5f, -0.5f};
    dpc_ab_f32_t ab;
    dpc_clarke_f32(&abc, &ab);
    return dpc_probe_near(ab.alpha, 1.0f, 0.0001f) +
           dpc_probe_near(ab.beta, 0.0f, 0.0001f);
}
#endif


#if DPC_CFG_MOD_PID
static int dpc_probe_mod_pid(void)
{
    const dpc_pid_cfg_f32_t cfg = {1.0f, 1.0f, 0.0f, 1.0f, 0.1f, 0.1f, -2.0f, 2.0f};
    dpc_pid_f32_t pid;
    return (dpc_pid_init_f32(&pid, &cfg) == DPC_OK) ?
           dpc_probe_near(dpc_pid_run_f32(&pid, 1.0f, 0.0f), 1.1f, 0.0002f) : 1;
}
#endif

#if DPC_CFG_MOD_GAINSCHED
static int dpc_probe_mod_gainsched(void)
{
    const dpc_gainsched_cfg_f32_t cfg = {0.0f, 2.0f, 1.0f, 3.0f, 0.0f, 2.0f};
    dpc_gainsched_f32_t sched;
    dpc_f32_t kp = 0.0f;
    dpc_f32_t ki = 0.0f;
    if (dpc_gainsched_init_f32(&sched, &cfg) != DPC_OK)
    {
        return 1;
    }
    dpc_gainsched_run_f32(&sched, 1.0f, &kp, &ki);
    return dpc_probe_near(kp, 2.0f, 0.0002f) +
           dpc_probe_near(ki, 1.0f, 0.0002f);
}
#endif

#if DPC_CFG_MOD_FF
static int dpc_probe_mod_ff(void)
{
    const dpc_ff_cfg_f32_t cfg = {1.0f, 0.0f, 0.0f, 0.0f, -2.0f, 2.0f};
    dpc_ff_f32_t ff;
    return (dpc_ff_init_f32(&ff, &cfg) == DPC_OK) ?
           dpc_probe_near(dpc_ff_run_f32(&ff, 1.0f, 0.0f, 0.0f), 1.0f, 0.0002f) : 1;
}
#endif

#if DPC_CFG_MOD_ADRC
static int dpc_probe_mod_adrc(void)
{
    const dpc_adrc_cfg_f32_t cfg = {0.01f, 1.0f, 10.0f, 2.0f, -10.0f, 10.0f};
    dpc_adrc_f32_t adrc;
    return (dpc_adrc_init_f32(&adrc, &cfg) == DPC_OK) ?
           dpc_probe_near(dpc_adrc_run_f32(&adrc, 1.0f, 0.0f), 2.0f, 0.0002f) : 1;
}
#endif

#if DPC_CFG_MOD_REPETITIVE
static int dpc_probe_mod_repetitive(void)
{
    const dpc_repetitive_cfg_f32_t cfg = {0.5f, 0.5f, -1.0f, 1.0f, 2u};
    dpc_repetitive_f32_t rep;
    return (dpc_repetitive_init_f32(&rep, &cfg) == DPC_OK) ?
           dpc_probe_near(dpc_repetitive_run_f32(&rep, 1.0f), 0.5f, 0.0002f) : 1;
}
#endif

#if DPC_CFG_MOD_DEADBEAT
static int dpc_probe_mod_deadbeat(void)
{
    const dpc_deadbeat_cfg_f32_t cfg = {0.5f, 1.0f, -2.0f, 2.0f};
    dpc_deadbeat_f32_t deadbeat;
    return (dpc_deadbeat_init_f32(&deadbeat, &cfg) == DPC_OK) ?
           dpc_probe_near(dpc_deadbeat_run_f32(&deadbeat, 1.0f, 0.0f), 1.0f, 0.0002f) : 1;
}
#endif

#if DPC_CFG_MOD_SMC
static int dpc_probe_mod_smc(void)
{
    const dpc_smc_cfg_f32_t cfg = {0.1f, 0.0f, 1.0f, 0.0f, 1.0f, -2.0f, 2.0f};
    dpc_smc_f32_t smc;
    return (dpc_smc_init_f32(&smc, &cfg) == DPC_OK) ?
           dpc_probe_near(dpc_smc_run_f32(&smc, 0.5f), 0.5f, 0.0002f) : 1;
}
#endif

#if DPC_CFG_MOD_SINEGEN
static int dpc_probe_mod_sinegen(void)
{
    dpc_sinegen_f32_t sine;
    return (dpc_sinegen_init_f32(&sine, 0.0f, 0.001f, 1.0f, 0.0f) == DPC_OK) ?
           dpc_probe_near(dpc_sinegen_run_f32(&sine), 0.0f, 0.0002f) : 1;
}
#endif

#if DPC_CFG_MOD_SCURVE
static int dpc_probe_mod_scurve(void)
{
    const dpc_scurve_cfg_f32_t cfg = {0.1f, 1.0f, 1.0f, 10.0f};
    dpc_scurve_f32_t curve;
    return (dpc_scurve_init_f32(&curve, &cfg) == DPC_OK) ?
           dpc_probe_near(dpc_scurve_run_f32(&curve, 1.0f), 0.01f, 0.0002f) : 1;
}
#endif

#if DPC_CFG_MOD_PI
static int dpc_probe_mod_pi(void)
{
    const dpc_pi_cfg_f32_t cfg = {1.0f, 1.0f, 0.1f, -1.0f, 1.0f};
    dpc_pi_f32_t pi;
    if (dpc_pi_init_f32(&pi, &cfg) != DPC_OK)
    {
        return 1;
    }
    return dpc_probe_near(dpc_pi_run_f32(&pi, 0.1f), 0.11f, 0.0001f);
}
#endif

#if DPC_CFG_MOD_RAMP
static int dpc_probe_mod_ramp(void)
{
    dpc_ramp_f32_t ramp;
    if (dpc_ramp_init_f32(&ramp, 1.0f, 1.0f, 0.1f) != DPC_OK)
    {
        return 1;
    }
    return dpc_probe_near(dpc_ramp_run_f32(&ramp, 1.0f), 0.1f, 0.0001f);
}
#endif

#if DPC_CFG_MOD_ADC_CAL
static int dpc_probe_mod_adc_cal(void)
{
    dpc_adc_cal_f32_t cal;
    if (dpc_adc_cal_init_f32(&cal, 2.0f, 10.0f) != DPC_OK)
    {
        return 1;
    }
    return dpc_probe_near(dpc_adc_cal_run_f32(&cal, 12.0f), 4.0f, 0.0001f);
}
#endif

#if DPC_CFG_MOD_RMS
static int dpc_probe_mod_rms(void)
{
    dpc_rms_f32_t rms;
    if (dpc_rms_init_f32(&rms, 0.1f, 0.1f) != DPC_OK)
    {
        return 1;
    }
    dpc_rms_update_f32(&rms, 4.0f);
    return dpc_probe_near(dpc_rms_value_f32(&rms), 2.828427f, 0.001f);
}
#endif

#if DPC_CFG_MOD_POWER
static int dpc_probe_mod_power(void)
{
    dpc_power_f32_t power;
    dpc_power_out_f32_t out;
    if (dpc_power_init_f32(&power, 0.1f, 0.1f) != DPC_OK)
    {
        return 1;
    }
    dpc_power_update_f32(&power, 10.0f, 2.0f);
    dpc_power_read_f32(&power, &out);
    return dpc_probe_near(out.active, 10.0f, 0.001f);
}
#endif

#if DPC_CFG_MOD_INTERLEAVE
static int dpc_probe_mod_interleave(void)
{
    dpc_interleave_f32_t interleave;
    if (dpc_interleave_init_f32(&interleave, 4u) != DPC_OK)
    {
        return 1;
    }
    return dpc_probe_near(dpc_interleave_phase_f32(&interleave, 2u, 0.0f), 0.5f, 0.0001f);
}
#endif

#if DPC_CFG_MOD_PHASE_SHIFT_EPS
static int dpc_probe_mod_phase_shift_eps(void)
{
    dpc_phase_shift_eps_out_f32_t out;
    dpc_phase_shift_eps_run_f32(0.0f, 0.0f, &out);
    return dpc_probe_near(out.secondary_a, 0.0f, 0.0001f) +
           dpc_probe_near(out.secondary_b, 0.5f, 0.0001f);
}
#endif


#if DPC_CFG_MOD_NTC
static int dpc_probe_mod_ntc(void)
{
    const dpc_ntc_cfg_f32_t cfg = {{0.1f, 0.3f, 0.5f, 0.7f, 0.9f},
                                   {120.0f, 80.0f, 40.0f, 0.0f, -40.0f}};
    dpc_ntc_f32_t ntc;
    dpc_f32_t temp_c = 0.0f;
    if ((dpc_ntc_init_f32(&ntc, &cfg) != DPC_OK) ||
        (dpc_ntc_run_f32(&ntc, 0.4f, &temp_c) != DPC_OK))
    {
        return 1;
    }
    return dpc_probe_near(temp_c, 60.0f, 0.001f);
}
#endif
#if DPC_CFG_MOD_ENERGY
static int dpc_probe_mod_energy(void)
{
    dpc_energy_f32_t energy;
    return ((dpc_energy_init_f32(&energy, 0.1f) == DPC_OK) &&
            (dpc_energy_run_f32(&energy, 3600.0f) == DPC_OK)) ?
            dpc_probe_near(dpc_energy_wh_f32(&energy), 0.1f, 0.001f) : 1;
}
#endif
#if DPC_CFG_MOD_THD
static int dpc_probe_mod_thd(void)
{
    dpc_thd_f32_t thd;
    dpc_f32_t result = -1.0f;
    if (dpc_thd_init_f32(&thd, 32u, 2u) != DPC_OK)
    {
        return 1;
    }
    for (uint16_t i = 0u; i < 32u; ++i)
    {
        if (dpc_thd_push_f32(&thd, 0.0f) != DPC_OK)
        {
            return 1;
        }
    }
    return (dpc_thd_read_f32(&thd, &result) == DPC_ERR_NUMERIC) ? 0 : 1;
}
#endif
#if DPC_CFG_MOD_I2T
static int dpc_probe_mod_i2t(void)
{
    dpc_i2t_f32_t i2t;
    return (dpc_i2t_init_f32(&i2t, 1.0f, 0.1f, 0.1f, 1.0f) == DPC_OK) ?
           ((dpc_i2t_run_f32(&i2t, 2.0f) == 1u) ? 0 : 1) : 1;
}
#endif
#if DPC_CFG_MOD_DERATE
static int dpc_probe_mod_derate(void)
{
    dpc_derate_f32_t derate;
    return (dpc_derate_init_f32(&derate, 50.0f, 100.0f, 0.2f) == DPC_OK) ?
           dpc_probe_near(dpc_derate_run_f32(&derate, 75.0f), 0.6f, 0.001f) : 1;
}
#endif
#if DPC_CFG_MOD_PLAUSIBILITY
static int dpc_probe_mod_plausibility(void)
{
    dpc_plausibility_f32_t check;
    if (dpc_plausibility_init_f32(&check, 1.0f, 0.5f, 2u, 2u) != DPC_OK)
    {
        return 1;
    }
    (void)dpc_plausibility_run_f32(&check, 0.0f, 2.0f);
    return dpc_plausibility_run_f32(&check, 0.0f, 2.0f) == 1u ? 0 : 1;
}
#endif
#if DPC_CFG_MOD_SOGI
static int dpc_probe_mod_sogi(void)
{
    dpc_sogi_f32_t a;
    dpc_ab_f32_t out;
    const dpc_sogi_cfg_f32_t cfg = {0.0001f,314.0f,1.0f,1.0f};

    return ((dpc_sogi_init_f32(&a,&cfg)==DPC_OK)&&(dpc_sogi_run_f32(&a,0.1f,&out)==DPC_OK))?0:1;
}
#endif
#if DPC_CFG_MOD_DSOGI_PLL
static int dpc_probe_mod_dsogi_pll(void)
{
    dpc_dsogi_pll_f32_t a;
    const dpc_dsogi_pll_cfg_f32_t cfg = {{0.0001f,10.0f,1000.0f,314.0f,200.0f,500.0f},1.0f,0.1f,0.2f,4u};
    const dpc_ab_f32_t ab={0.5f,0.0f};

    return ((dpc_dsogi_pll_init_f32(&a,&cfg)==DPC_OK)&&(dpc_dsogi_pll_run_f32(&a,&ab)==DPC_OK))?0:1;
}
#endif
#if DPC_CFG_MOD_FREQMEAS
static int dpc_probe_mod_freqmeas(void)
{
    dpc_freqmeas_f32_t a;
    const dpc_freqmeas_cfg_f32_t cfg={0.0001f,0.1f,40.0f,60.0f,400u};

    return ((dpc_freqmeas_init_f32(&a,&cfg)==DPC_OK)&&(dpc_freqmeas_run_f32(&a,0.1f)==DPC_OK))?0:1;
}
#endif
#if DPC_CFG_MOD_DOB
static int dpc_probe_mod_dob(void)
{
    dpc_dob_f32_t a;
    const dpc_dob_cfg_f32_t cfg={0.8f,0.2f,0.5f,0.2f,10.0f};

    return ((dpc_dob_init_f32(&a,&cfg)==DPC_OK)&&(dpc_dob_run_f32(&a,0.0f,0.0f)==DPC_OK))?0:1;
}
#endif
#if DPC_CFG_MOD_DDSRF_PLL
static int dpc_probe_mod_ddsrf_pll(void)
{
    dpc_ddsrf_pll_f32_t a;
    const dpc_ddsrf_pll_cfg_f32_t cfg = {{0.0001f,10.0f,1000.0f,314.0f,200.0f,500.0f},0.001f,0.1f,0.2f,4u};
    const dpc_ab_f32_t ab={0.5f,0.0f};

    return ((dpc_ddsrf_pll_init_f32(&a,&cfg)==DPC_OK)&&(dpc_ddsrf_pll_run_f32(&a,&ab)==DPC_OK))?0:1;
}
#endif
#if DPC_CFG_MOD_SOGI_FLL
static int dpc_probe_mod_sogi_fll(void)
{
    dpc_sogi_fll_f32_t a;
    const dpc_sogi_fll_cfg_f32_t cfg={0.0001f,314.0f,250.0f,400.0f,1.0f,50.0f,0.1f};

    return ((dpc_sogi_fll_init_f32(&a,&cfg)==DPC_OK)&&(dpc_sogi_fll_run_f32(&a,0.1f)==DPC_OK))?0:1;
}
#endif
#if DPC_CFG_MOD_EKF
static int dpc_probe_mod_ekf(void)
{
    dpc_ekf_f32_t a;
    const dpc_ekf_cfg_f32_t cfg={0.0001f,0.001f,0.1f,0.01f,1000.0f};

    return ((dpc_ekf_init_f32(&a,&cfg)==DPC_OK)&&(dpc_ekf_run_f32(&a,0.1f)==DPC_OK))?0:1;
}
#endif
#if DPC_CFG_MOD_LUENBERGER
static int dpc_probe_mod_luenberger(void)
{
    dpc_luenberger_f32_t a;
    const dpc_luenberger_cfg_f32_t cfg={0.9f,0.0f,0.0f,0.8f,0.1f,0.1f,1.0f,0.0f,0.5f,0.0f};

    return ((dpc_luenberger_init_f32(&a,&cfg)==DPC_OK)&&(dpc_luenberger_run_f32(&a,0.1f,0.1f)==DPC_OK))?0:1;
}
#endif
#if DPC_CFG_MOD_RELAY_TUNE
static int dpc_probe_mod_relay_tune(void)
{
    dpc_relay_tune_f32_t a;
    dpc_f32_t command=0.0f;
    const dpc_relay_tune_cfg_f32_t cfg={0.001f,0.1f,0.05f,2u,4u};

    return ((dpc_relay_tune_init_f32(&a,&cfg)==DPC_OK)&&(dpc_relay_tune_run_f32(&a,0.0f,0.0f,&command)==DPC_OK))?0:1;
}
#endif
#if DPC_CFG_MOD_FAULT
static int dpc_probe_mod_fault(void)
{
    dpc_fault_t fault = {0u};
    dpc_fault_set(&fault, DPC_FAULT_INPUT);
    if ((fault.active & DPC_FAULT_INPUT) == 0u)
    {
        return 1;
    }
    dpc_fault_clear(&fault, DPC_FAULT_INPUT);
    return (fault.active == 0u) ? 0 : 1;
}
#endif

#if DPC_CFG_MOD_THRESH
static int dpc_probe_mod_thresh(void)
{
    dpc_thresh_f32_t thresh;
    if (dpc_thresh_init_f32(&thresh, 2.0f, 1.0f, 2u) != DPC_OK)
    {
        return 1;
    }
    if (dpc_thresh_run_f32(&thresh, 3.0f) != 0u)
    {
        return 1;
    }
    return (dpc_thresh_run_f32(&thresh, 3.0f) == 1u) ? 0 : 1;
}
#endif

#if DPC_CFG_MOD_SPWM
static int dpc_probe_mod_spwm(void)
{
    dpc_spwm_1ph_out_f32_t out;
    if (dpc_spwm_1ph_run_f32(0.5f, 0.02f, DPC_SPWM_BIPOLAR, &out) != DPC_OK)
    {
        return 1;
    }
    return dpc_probe_near(out.leg_a - out.leg_b, 0.5f, 1.0e-5f);
}
#endif

#if DPC_CFG_MOD_MINPULSE
static int dpc_probe_mod_minpulse(void)
{
    const dpc_minpulse_cfg_f32_t cfg = {0.08f, DPC_MINPULSE_SNAP, 0u};
    dpc_minpulse_f32_t           mp;
    dpc_f32_t                    out = 0.0f;
    if ((dpc_minpulse_init_f32(&mp, &cfg) != DPC_OK) || (dpc_minpulse_run_f32(&mp, 0.02f, &out) != DPC_OK))
    {
        return 1;
    }
    return dpc_probe_near(out, 0.0f, 1.0e-5f);
}
#endif

#if DPC_CFG_MOD_DPWM
static int dpc_probe_mod_dpwm(void)
{
    const dpc_ab_f32_t vec = {0.4f, 0.1f};
    dpc_dpwm_out_f32_t out;
    if (dpc_dpwm_run_f32(&vec, 0.02f, DPC_DPWM_1, &out) != DPC_OK)
    {
        return 1;
    }
    return dpc_probe_near(out.duty.a, 0.98f, 1.0e-5f);
}
#endif

#if DPC_CFG_MOD_THI
static int dpc_probe_mod_thi(void)
{
    const dpc_ab_f32_t vec = {0.5f, 0.0f};
    dpc_abc_f32_t      duty;
    if (dpc_thi_ab_run_f32(&vec, DPC_THI_K3_OPT_F32, 0.02f, &duty) != DPC_OK)
    {
        return 1;
    }
    return dpc_probe_near(duty.a - duty.b, 0.75f, 1.0e-5f);
}
#endif

#if DPC_CFG_MOD_OVERMOD
static int dpc_probe_mod_overmod(void)
{
    const dpc_overmod_cfg_f32_t cfg = {1.0f, 1u, 0u};
    const dpc_ab_f32_t          vec = {0.4f, 0.0f};
    dpc_overmod_f32_t           om;
    dpc_overmod_out_f32_t       out;
    if ((dpc_overmod_init_f32(&om, &cfg) != DPC_OK) || (dpc_overmod_run_f32(&om, &vec, &out) != DPC_OK))
    {
        return 1;
    }
    return (out.region == DPC_OVERMOD_LINEAR) ? dpc_probe_near(out.out.alpha, 0.4f, 1.0e-5f) : 1;
}
#endif

#if DPC_CFG_MOD_DITHER
static int dpc_probe_mod_dither(void)
{
    const dpc_dither_cfg_f32_t cfg = {100000.0f, 0.05f, 90000.0f, 110000.0f, 4u, 1u, DPC_DITHER_TRIANGLE, 0u};
    dpc_dither_f32_t           dither;
    dpc_f32_t                  freq = 0.0f;
    if ((dpc_dither_init_f32(&dither, &cfg) != DPC_OK) || (dpc_dither_run_f32(&dither, 1u, &freq) != DPC_OK))
    {
        return 1;
    }
    return dpc_probe_near(freq, 95000.0f, 1.0e-2f);
}
#endif

#if DPC_CFG_MOD_QMATH
static int dpc_probe_mod_qmath(void)
{
    dpc_sincos_q15_t sc;
    dpc_trig_sincos_q15(16384u, &sc);
    return ((sc.sin >= 32765) && (sc.cos >= -2) && (sc.cos <= 2)) ? 0 : 1;
}
#endif

#if DPC_CFG_MOD_PI_Q31
static int dpc_probe_mod_pi_q31(void)
{
    const dpc_pi_cfg_q31_t cfg = {1073741824L, 214748364L, 0u, 0u, -DPC_Q31_MAX, DPC_Q31_MAX};
    dpc_pi_q31_t           pi;
    if (dpc_pi_init_q31(&pi, &cfg) != DPC_OK)
    {
        return 1;
    }
    return (dpc_pi_run_q31(&pi, 1000000L) > 500000L) ? 0 : 1;
}
#endif

#if DPC_CFG_MOD_SVPWM_Q15
static int dpc_probe_mod_svpwm_q15(void)
{
    const dpc_ab_q15_t  ab = {0, 0};
    dpc_svpwm_out_q15_t out;
    if (dpc_svpwm_step_q15(&ab, &out) != DPC_OK)
    {
        return 1;
    }
    return ((out.da == DPC_Q15_ONE_HALF) && (out.db == DPC_Q15_ONE_HALF) && (out.dc == DPC_Q15_ONE_HALF)) ? 0 : 1;
}
#endif

#if DPC_CFG_MOD_2P2Z || \
    DPC_CFG_MOD_3P3Z || \
    DPC_CFG_MOD_PR || \
    DPC_CFG_MOD_NOTCH || \
    DPC_CFG_MOD_SRF_PLL || \
    DPC_CFG_MOD_SOGI_PLL || \
    DPC_CFG_MOD_ATO || \
    DPC_CFG_MOD_SMO || \
    DPC_CFG_MOD_FLUX || \
    DPC_CFG_MOD_FRA || \
    DPC_CFG_MOD_SOFTSTART || \
    DPC_CFG_MOD_ZCD || \
    DPC_CFG_MOD_SVPWM || \
    DPC_CFG_MOD_DEADTIME_COMP || \
    DPC_CFG_MOD_PHASE_SHIFT || \
    DPC_CFG_MOD_PFM || \
    DPC_CFG_MOD_BURST
static int dpc_probe_build_only(void)
{
    return 0;
}
#endif

typedef struct
{
    const char *name;
    int (*run)(void);
} dpc_module_test_t;

static const dpc_module_test_t dpc_module_tests[] =
{
#if DPC_CFG_MOD_CONST
    {"MOD_CONST", dpc_probe_mod_const},
#endif
#if DPC_CFG_MOD_FASTMATH
    {"MOD_FASTMATH", dpc_probe_mod_fastmath},
#endif
#if DPC_CFG_MOD_POLY
    {"MOD_POLY", dpc_probe_mod_poly},
#endif
#if DPC_CFG_MOD_INTERP2D
    {"MOD_INTERP2D", dpc_probe_mod_interp2d},
#endif
#if DPC_CFG_MOD_MATRIX
    {"MOD_MATRIX", dpc_probe_mod_matrix},
#endif
#if DPC_CFG_MOD_STAT
    {"MOD_STAT", dpc_probe_mod_stat},
#endif
#if DPC_CFG_MOD_BASIC
    {"MOD_BASIC", dpc_probe_mod_basic},
#endif
#if DPC_CFG_MOD_ANGLE
    {"MOD_ANGLE", dpc_probe_mod_angle},
#endif
#if DPC_CFG_MOD_TRIG
    {"MOD_TRIG", dpc_probe_mod_trig},
#endif
#if DPC_CFG_MOD_INTERP1D
    {"MOD_INTERP1D", dpc_probe_mod_interp1d},
#endif
#if DPC_CFG_MOD_HPF1
    {"MOD_HPF1", dpc_probe_mod_hpf1},
#endif
#if DPC_CFG_MOD_MAVG
    {"MOD_MAVG", dpc_probe_mod_mavg},
#endif
#if DPC_CFG_MOD_INTEGRATOR
    {"MOD_INTEGRATOR", dpc_probe_mod_integrator},
#endif
#if DPC_CFG_MOD_MEDIAN
    {"MOD_MEDIAN", dpc_probe_mod_median},
#endif
#if DPC_CFG_MOD_DIFF
    {"MOD_DIFF", dpc_probe_mod_diff},
#endif
#if DPC_CFG_MOD_GOERTZEL
    {"MOD_GOERTZEL", dpc_probe_mod_goertzel},
#endif
#if DPC_CFG_MOD_SYMCOMP
    {"MOD_SYMCOMP", dpc_probe_mod_symcomp},
#endif
#if DPC_CFG_MOD_FIR
    {"MOD_FIR", dpc_probe_mod_fir},
#endif
#if DPC_CFG_MOD_SDFT
    {"MOD_SDFT", dpc_probe_mod_sdft},
#endif
#if DPC_CFG_MOD_KALMAN1
    {"MOD_KALMAN1", dpc_probe_mod_kalman1},
#endif
#if DPC_CFG_MOD_LPF1
    {"MOD_LPF1", dpc_probe_mod_lpf1},
#endif
#if DPC_CFG_MOD_BIQUAD
    {"MOD_BIQUAD", dpc_probe_mod_biquad},
#endif
#if DPC_CFG_MOD_TRANSFORM
    {"MOD_TRANSFORM", dpc_probe_mod_transform},
#endif
#if DPC_CFG_MOD_PID
    {"MOD_PID", dpc_probe_mod_pid},
#endif
#if DPC_CFG_MOD_GAINSCHED
    {"MOD_GAINSCHED", dpc_probe_mod_gainsched},
#endif
#if DPC_CFG_MOD_FF
    {"MOD_FF", dpc_probe_mod_ff},
#endif
#if DPC_CFG_MOD_ADRC
    {"MOD_ADRC", dpc_probe_mod_adrc},
#endif
#if DPC_CFG_MOD_REPETITIVE
    {"MOD_REPETITIVE", dpc_probe_mod_repetitive},
#endif
#if DPC_CFG_MOD_DEADBEAT
    {"MOD_DEADBEAT", dpc_probe_mod_deadbeat},
#endif
#if DPC_CFG_MOD_SMC
    {"MOD_SMC", dpc_probe_mod_smc},
#endif
#if DPC_CFG_MOD_SINEGEN
    {"MOD_SINEGEN", dpc_probe_mod_sinegen},
#endif
#if DPC_CFG_MOD_SCURVE
    {"MOD_SCURVE", dpc_probe_mod_scurve},
#endif
#if DPC_CFG_MOD_PI
    {"MOD_PI", dpc_probe_mod_pi},
#endif
#if DPC_CFG_MOD_RAMP
    {"MOD_RAMP", dpc_probe_mod_ramp},
#endif
#if DPC_CFG_MOD_ADC_CAL
    {"MOD_ADC_CAL", dpc_probe_mod_adc_cal},
#endif
#if DPC_CFG_MOD_RMS
    {"MOD_RMS", dpc_probe_mod_rms},
#endif
#if DPC_CFG_MOD_POWER
    {"MOD_POWER", dpc_probe_mod_power},
#endif
#if DPC_CFG_MOD_INTERLEAVE
    {"MOD_INTERLEAVE", dpc_probe_mod_interleave},
#endif
#if DPC_CFG_MOD_PHASE_SHIFT_EPS
    {"MOD_PHASE_SHIFT_EPS", dpc_probe_mod_phase_shift_eps},
#endif
#if DPC_CFG_MOD_NTC
    {"MOD_NTC", dpc_probe_mod_ntc},
#endif
#if DPC_CFG_MOD_ENERGY
    {"MOD_ENERGY", dpc_probe_mod_energy},
#endif
#if DPC_CFG_MOD_THD
    {"MOD_THD", dpc_probe_mod_thd},
#endif
#if DPC_CFG_MOD_I2T
    {"MOD_I2T", dpc_probe_mod_i2t},
#endif
#if DPC_CFG_MOD_DERATE
    {"MOD_DERATE", dpc_probe_mod_derate},
#endif
#if DPC_CFG_MOD_PLAUSIBILITY
    {"MOD_PLAUSIBILITY", dpc_probe_mod_plausibility},
#endif
#if DPC_CFG_MOD_SOGI
    {"MOD_SOGI", dpc_probe_mod_sogi},
#endif
#if DPC_CFG_MOD_DSOGI_PLL
    {"MOD_DSOGI_PLL", dpc_probe_mod_dsogi_pll},
#endif
#if DPC_CFG_MOD_FREQMEAS
    {"MOD_FREQMEAS", dpc_probe_mod_freqmeas},
#endif
#if DPC_CFG_MOD_DOB
    {"MOD_DOB", dpc_probe_mod_dob},
#endif
#if DPC_CFG_MOD_DDSRF_PLL
    {"MOD_DDSRF_PLL", dpc_probe_mod_ddsrf_pll},
#endif
#if DPC_CFG_MOD_SOGI_FLL
    {"MOD_SOGI_FLL", dpc_probe_mod_sogi_fll},
#endif
#if DPC_CFG_MOD_EKF
    {"MOD_EKF", dpc_probe_mod_ekf},
#endif
#if DPC_CFG_MOD_LUENBERGER
    {"MOD_LUENBERGER", dpc_probe_mod_luenberger},
#endif
#if DPC_CFG_MOD_RELAY_TUNE
    {"MOD_RELAY_TUNE", dpc_probe_mod_relay_tune},
#endif
#if DPC_CFG_MOD_FAULT
    {"MOD_FAULT", dpc_probe_mod_fault},
#endif
#if DPC_CFG_MOD_THRESH
    {"MOD_THRESH", dpc_probe_mod_thresh},
#endif
#if DPC_CFG_MOD_2P2Z
    {"MOD_2P2Z", dpc_probe_build_only},
#endif
#if DPC_CFG_MOD_3P3Z
    {"MOD_3P3Z", dpc_probe_build_only},
#endif
#if DPC_CFG_MOD_PR
    {"MOD_PR", dpc_probe_build_only},
#endif
#if DPC_CFG_MOD_NOTCH
    {"MOD_NOTCH", dpc_probe_build_only},
#endif
#if DPC_CFG_MOD_SRF_PLL
    {"MOD_SRF_PLL", dpc_probe_build_only},
#endif
#if DPC_CFG_MOD_SOGI_PLL
    {"MOD_SOGI_PLL", dpc_probe_build_only},
#endif
#if DPC_CFG_MOD_ATO
    {"MOD_ATO", dpc_probe_build_only},
#endif
#if DPC_CFG_MOD_SMO
    {"MOD_SMO", dpc_probe_build_only},
#endif
#if DPC_CFG_MOD_FLUX
    {"MOD_FLUX", dpc_probe_build_only},
#endif
#if DPC_CFG_MOD_FRA
    {"MOD_FRA", dpc_probe_build_only},
#endif
#if DPC_CFG_MOD_SOFTSTART
    {"MOD_SOFTSTART", dpc_probe_build_only},
#endif
#if DPC_CFG_MOD_ZCD
    {"MOD_ZCD", dpc_probe_build_only},
#endif
#if DPC_CFG_MOD_SVPWM
    {"MOD_SVPWM", dpc_probe_build_only},
#endif
#if DPC_CFG_MOD_DEADTIME_COMP
    {"MOD_DEADTIME_COMP", dpc_probe_build_only},
#endif
#if DPC_CFG_MOD_PHASE_SHIFT
    {"MOD_PHASE_SHIFT", dpc_probe_build_only},
#endif
#if DPC_CFG_MOD_PFM
    {"MOD_PFM", dpc_probe_build_only},
#endif
#if DPC_CFG_MOD_BURST
    {"MOD_BURST", dpc_probe_build_only},
#endif
#if DPC_CFG_MOD_SPWM
    {"MOD_SPWM", dpc_probe_mod_spwm},
#endif
#if DPC_CFG_MOD_MINPULSE
    {"MOD_MINPULSE", dpc_probe_mod_minpulse},
#endif
#if DPC_CFG_MOD_DPWM
    {"MOD_DPWM", dpc_probe_mod_dpwm},
#endif
#if DPC_CFG_MOD_THI
    {"MOD_THI", dpc_probe_mod_thi},
#endif
#if DPC_CFG_MOD_OVERMOD
    {"MOD_OVERMOD", dpc_probe_mod_overmod},
#endif
#if DPC_CFG_MOD_DITHER
    {"MOD_DITHER", dpc_probe_mod_dither},
#endif
#if DPC_CFG_MOD_QMATH
    {"MOD_QMATH", dpc_probe_mod_qmath},
#endif
#if DPC_CFG_MOD_PI_Q31
    {"MOD_PI_Q31", dpc_probe_mod_pi_q31},
#endif
#if DPC_CFG_MOD_SVPWM_Q15
    {"MOD_SVPWM_Q15", dpc_probe_mod_svpwm_q15},
#endif
#if DPC_CFG_MOD_GLITCH_MAVG
    {"MOD_GLITCH_MAVG", dpc_probe_mod_glitch_mavg},
#endif
};

int main(int argc, char **argv)
{
    size_t i;
    if (argc != 2)
    {
        return 2;
    }
    for (i = 0u; i < sizeof(dpc_module_tests) / sizeof(dpc_module_tests[0]); ++i)
    {
        if (strcmp(argv[1], dpc_module_tests[i].name) == 0)
        {
            return dpc_module_tests[i].run();
        }
    }
    return 2;
}
