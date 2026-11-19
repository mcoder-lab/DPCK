/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_m3_motor_checks.c
 *  @brief 独立 PMSM 电压方程生成 Rs/Ld/Lq/ψf 数据并验证 FOC 自动整定闭环。
 */
#include "dpc_m3_full_checks.h"
#include "dpck.h"
#include "dpc_test_nonfinite_f32.h"
#include "L3/app/motor/ident/dpc_motor_id_f32.h"
#include "L3/app/motor/foc/dpc_foc_current_f32.h"
#include "L2/ctrl/observer/dpc_flux_f32.h"
#include "L0/core/dpc_finite.h"

#define DPC_M3_CHECK(cond)                                                                                             \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(cond))                                                                                                   \
        {                                                                                                              \
            return __LINE__;                                                                                           \
        }                                                                                                              \
    }                                                                                                                  \
    while (0)

static dpc_motor_id_cfg_f32_t dpc_priv_id_cfg(void)
{
    dpc_motor_id_cfg_f32_t cfg = {0};
    cfg.ts                     = 5.0e-5f;
    cfg.min_current            = 0.3f;
    cfg.min_di                 = 15.0f;
    cfg.min_omega              = 20.0f;
    cfg.current_limit          = 10.0f;
    cfg.voltage_limit          = 40.0f;
    cfg.rs_max                 = 5.0f;
    cfg.inductance_max         = 0.1f;
    cfg.flux_max               = 1.0f;
    cfg.min_samples            = 48u;
    return cfg;
}

static uint32_t dpc_priv_motor_identify(dpc_motor_id_f32_t *ident)
{
    dpc_motor_id_sample_f32_t measurement = {0};
    measurement.valid                     = 1u;
    DPC_M3_CHECK(dpc_motor_id_begin_f32(ident, DPC_MOTOR_ID_LD) == DPC_ERR_STATE);
    DPC_M3_CHECK(dpc_motor_id_begin_f32(ident, DPC_MOTOR_ID_RS) == DPC_OK);
    DPC_M3_CHECK(dpc_motor_id_finish_f32(ident) == DPC_ERR_STATE);
    measurement.id = 0.01f;
    measurement.vd = 0.0035f;
    DPC_M3_CHECK(dpc_motor_id_sample_f32(ident, &measurement) == DPC_ERR_STATE);
    for (uint32_t n = 0u; n < 128u; ++n)
    {
        /* Rs 使用稳定直流平台，拒绝第一次阶跃之后才开始累计。 */
        measurement.id            = 2.0f;
        measurement.iq            = 0.0f;
        measurement.vd            = 0.35f * measurement.id;
        measurement.vq            = 0.0f;
        measurement.omega         = 0.0f;
        const dpc_status_t status = dpc_motor_id_sample_f32(ident, &measurement);
        DPC_M3_CHECK(status == ((n == 0u) ? DPC_ERR_STATE : DPC_OK));
    }
    DPC_M3_CHECK(dpc_motor_id_finish_f32(ident) == DPC_OK);
    DPC_M3_CHECK(ident->result.rs > 0.3499f && ident->result.rs < 0.3501f);
    DPC_M3_CHECK(dpc_motor_id_begin_f32(ident, DPC_MOTOR_ID_LD) == DPC_OK);
    for (uint32_t n = 0u; n < 128u; ++n)
    {
        measurement.id            = 1.0f + 0.005f * (dpc_f32_t)n;
        measurement.vd            = 0.35f * measurement.id + 0.2f;
        measurement.vq            = 0.0f;
        const dpc_status_t status = dpc_motor_id_sample_f32(ident, &measurement);
        DPC_M3_CHECK(status == ((n == 0u) ? DPC_ERR_STATE : DPC_OK));
    }
    DPC_M3_CHECK(dpc_motor_id_finish_f32(ident) == DPC_OK);
    DPC_M3_CHECK(ident->result.ld > 0.00199f && ident->result.ld < 0.00201f);
    DPC_M3_CHECK(dpc_motor_id_begin_f32(ident, DPC_MOTOR_ID_LQ) == DPC_OK);
    for (uint32_t n = 0u; n < 128u; ++n)
    {
        measurement.id            = 0.0f;
        measurement.vd            = 0.0f;
        measurement.iq            = 0.5f + 0.006f * (dpc_f32_t)n;
        measurement.vq            = 0.35f * measurement.iq + 0.3f;
        const dpc_status_t status = dpc_motor_id_sample_f32(ident, &measurement);
        DPC_M3_CHECK(status == ((n == 0u) ? DPC_ERR_STATE : DPC_OK));
    }
    DPC_M3_CHECK(dpc_motor_id_finish_f32(ident) == DPC_OK);
    DPC_M3_CHECK(ident->result.lq > 0.00249f && ident->result.lq < 0.00251f);
    DPC_M3_CHECK(dpc_motor_id_begin_f32(ident, DPC_MOTOR_ID_FLUX) == DPC_OK);
    for (uint32_t n = 0u; n < 128u; ++n)
    {
        measurement.id            = -1.0f;
        measurement.iq            = 2.0f;
        measurement.omega         = 100.0f;
        measurement.vq            = 0.35f * 2.0f + 100.0f * (0.002f * -1.0f + 0.04f);
        measurement.vd            = 0.0f;
        const dpc_status_t status = dpc_motor_id_sample_f32(ident, &measurement);
        DPC_M3_CHECK(status == ((n == 0u) ? DPC_ERR_STATE : DPC_OK));
    }
    DPC_M3_CHECK(dpc_motor_id_finish_f32(ident) == DPC_OK);
    DPC_M3_CHECK(ident->result.valid_mask == DPC_MOTOR_ID_ALL);
    DPC_M3_CHECK(ident->result.flux > 0.0399f && ident->result.flux < 0.0401f);
    return 0u;
}

static uint32_t dpc_priv_motor_closed_loop(const dpc_motor_autotune_out_f32_t *tuned)
{
    dpc_foc_current_cfg_f32_t cfg = {0};
    cfg.d                         = tuned->d;
    cfg.q                         = tuned->q;
    cfg.ld                        = tuned->ld;
    cfg.lq                        = tuned->lq;
    cfg.flux                      = tuned->flux;
    cfg.duty_guard                = 0.02f;
    cfg.dead_band                 = 0.1f;
    cfg.dead_fraction             = 0.0f;
    dpc_foc_current_f32_t foc;
    DPC_M3_CHECK(dpc_foc_current_init_f32(&foc, &cfg) == DPC_OK);
    dpc_f32_t id    = 0.0f;
    dpc_f32_t iq    = 0.0f;
    dpc_f32_t theta = 0.0f;
    for (uint32_t n = 0u; n < 12000u; ++n)
    {
        dpc_sincos_f32_t sc;
        dpc_trig_sincos_f32(theta, &sc);
        const dpc_dq_f32_t       model_dq = {id, iq};
        dpc_ab_f32_t             ab;
        dpc_foc_current_in_f32_t in = {0};
        dpc_park_inv_f32(&model_dq, &sc, &ab);
        dpc_clarke_inv_f32(&ab, &in.i);
        in.ref.d   = 0.0f;
        in.ref.q   = (n < 8000u) ? 3.0f : -1.5f;
        in.theta_e = theta;
        in.omega_e = 80.0f;
        in.vdc     = 60.0f;
        in.inv_vdc = 1.0f / 60.0f;
        dpc_foc_current_out_f32_t out;
        dpc_foc_current_run_f32(&foc, &in, &out);
        const dpc_f32_t did = (out.voltage.d - 0.35f * id + 80.0f * 0.0025f * iq) / 0.002f;
        const dpc_f32_t diq = (out.voltage.q - 0.35f * iq - 80.0f * (0.002f * id + 0.04f)) / 0.0025f;
        id += 5.0e-5f * did;
        iq += 5.0e-5f * diq;
        theta += 80.0f * 5.0e-5f;
        if (theta >= DPC_M_TWO_PI_F32)
        {
            theta -= DPC_M_TWO_PI_F32;
        }
        DPC_M3_CHECK(dpc_isfinite_f32(id) && dpc_isfinite_f32(iq));
    }
    DPC_M3_CHECK(id > -0.1f && id < 0.1f);
    DPC_M3_CHECK(iq > -1.65f && iq < -1.35f);
    return 0u;
}

uint32_t dpc_test_m3_motor_ident(void)
{
    dpc_motor_id_f32_t     ident;
    dpc_motor_id_cfg_f32_t cfg = dpc_priv_id_cfg();
    DPC_M3_CHECK(dpc_motor_id_init_f32(NULL, &cfg) == DPC_ERR_PARAM);
    DPC_M3_CHECK(dpc_motor_id_init_f32(&ident, NULL) == DPC_ERR_PARAM);
    cfg.ts = DPC_TEST_NAN_F32;
    DPC_M3_CHECK(dpc_motor_id_init_f32(&ident, &cfg) == DPC_ERR_PARAM);
    cfg               = dpc_priv_id_cfg();
    cfg.current_limit = 0.2f;
    DPC_M3_CHECK(dpc_motor_id_init_f32(&ident, &cfg) == DPC_ERR_RANGE);
    cfg = dpc_priv_id_cfg();
    DPC_M3_CHECK(dpc_motor_id_init_f32(&ident, &cfg) == DPC_OK);
    DPC_M3_CHECK(dpc_priv_motor_identify(&ident) == 0u);
    dpc_motor_autotune_out_f32_t tuned;
    DPC_M3_CHECK(dpc_motor_autotune_f32(NULL, 5.0e-5f, 200.0f, 25.0f, &tuned) == DPC_ERR_PARAM);
    DPC_M3_CHECK(dpc_motor_autotune_f32(&ident.result, 5.0e-5f, 4000.0f, 25.0f, &tuned) == DPC_ERR_RANGE);
    DPC_M3_CHECK(dpc_motor_autotune_f32(&ident.result, 5.0e-5f, 200.0f, 25.0f, &tuned) == DPC_OK);
    DPC_M3_CHECK(tuned.d.kp > 2.50f && tuned.d.kp < 2.52f);
    DPC_M3_CHECK(tuned.q.kp > 3.13f && tuned.q.kp < 3.15f);
    DPC_M3_CHECK(tuned.d.ki > 439.0f && tuned.d.ki < 441.0f);
    DPC_M3_CHECK(dpc_priv_motor_closed_loop(&tuned) == 0u);
    /* 电压方程 flux observer 不允许零速冒充有效。 */
    dpc_flux_f32_t     flux;
    dpc_flux_cfg_f32_t flux_cfg = {5.0e-5f, 0.35f, 0.002f, 0.0025f, 0.002f, 20.0f, 0.2f};
    DPC_M3_CHECK(dpc_flux_init_f32(NULL, &flux_cfg) == DPC_ERR_PARAM);
    DPC_M3_CHECK(dpc_flux_init_f32(&flux, NULL) == DPC_ERR_PARAM);
    flux_cfg.omega_min = DPC_TEST_NAN_F32;
    DPC_M3_CHECK(dpc_flux_init_f32(&flux, &flux_cfg) == DPC_ERR_PARAM);
    flux_cfg.omega_min = 20.0f;
    DPC_M3_CHECK(dpc_flux_init_f32(&flux, &flux_cfg) == DPC_OK);
    for (uint32_t n = 0u; n < 2000u; ++n)
    {
        const dpc_f32_t    id     = -1.0f;
        const dpc_f32_t    iq     = 2.0f;
        const dpc_f32_t    omega  = 100.0f;
        const dpc_f32_t    vq     = 0.35f * iq + omega * (0.002f * id + 0.04f);
        const dpc_status_t status = dpc_flux_run_f32(&flux, vq, id, iq, omega);
        DPC_M3_CHECK(status == ((n == 0u) ? DPC_ERR_STATE : DPC_OK));
    }
    DPC_M3_CHECK(flux.valid == 1u && flux.flux > 0.0399f && flux.flux < 0.0401f);
    DPC_M3_CHECK(dpc_flux_run_f32(&flux, 4.5f, -1.0f, 2.0f, 0.0f) == DPC_ERR_STATE);
    DPC_M3_CHECK(flux.valid == 0u);
    DPC_M3_CHECK(dpc_flux_run_f32(&flux, DPC_TEST_NAN_F32, -1.0f, 2.0f, 100.0f) == DPC_ERR_PARAM);
#if DPC_CFG_ENABLE_F64
    dpc_flux_f64_t     flux64;
    dpc_flux_cfg_f64_t cfg64 = {5.0e-5, 0.35, 0.002, 0.0025, 0.002, 20.0, 0.2};
    DPC_M3_CHECK(dpc_flux_init_f64(&flux64, &cfg64) == DPC_OK);
    DPC_M3_CHECK(dpc_flux_run_f64(&flux64, 4.5, -1.0, 2.0, 100.0) == DPC_ERR_STATE);
    DPC_M3_CHECK(dpc_flux_run_f64(&flux64, 4.5, -1.0, 2.0, 100.0) == DPC_OK);
    DPC_M3_CHECK(flux64.flux > 0.039999 && flux64.flux < 0.040001);
#endif
    return 0u;
}
