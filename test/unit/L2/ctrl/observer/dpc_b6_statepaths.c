/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_b6_statepaths.c
 *  @brief B6 仪器化失锁、协方差、异常样本及恢复路径回归。
 */
#include "dpck.h"
#include "dpc_test_nonfinite_f32.h"
#include "unity.h"
#include <stddef.h>

void b6_state_srf_pll(void);
void b6_state_flux(void);
void b6_state_fra(void);
void b6_state_dsogi_pll(void);
void b6_state_dob(void);
void b6_state_ekf(void);
void b6_state_luenberger(void);
void b6_state_relay_tune(void);
void b6_state_sogi_fll(void);

void b6_state_srf_pll(void)
{
    const dpc_srf_pll_cfg_f32_t cfg = {0.0001f,30.0f,1000.0f,314.0f,200.0f,500.0f};
    dpc_srf_pll_guard_f32_t guard;
    dpc_ab_f32_t ab = {0.5f,0.0f};
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM, dpc_srf_pll_guard_init_f32(&guard,NULL,0.1f,0.1f,4u));
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_srf_pll_guard_init_f32(&guard,&cfg,0.1f,0.1f,4u));
    guard.pll.theta = 3.14159265f;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_srf_pll_guard_run_f32(&guard,&ab));
    TEST_ASSERT_EQUAL_UINT16(0u,guard.valid);
    guard.pll.theta = 0.0f;
    ab.alpha=0.0f; ab.beta=0.5f;
    TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_srf_pll_guard_run_f32(&guard,&ab));
    TEST_ASSERT_EQUAL_UINT16(0u,guard.valid);
    ab.alpha=0.5f; ab.beta=0.0f;
    for (uint16_t i=0u;i<5u;++i)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK, dpc_srf_pll_guard_run_f32(&guard,&ab));
    }
    TEST_ASSERT_EQUAL_UINT16(1u,guard.valid);
    ab.alpha=-3.0f; ab.beta=0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE, dpc_srf_pll_guard_run_f32(&guard,&ab));
    TEST_ASSERT_EQUAL_UINT16(0u,guard.valid);
}
void b6_state_flux(void)
{
    const dpc_flux_cfg_f32_t cfg={0.0001f,1.0f,0.001f,0.001f,0.01f,20.0f,1.0f};
    dpc_flux_f32_t obs;
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_flux_init_f32(&obs,&cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,dpc_flux_run_f32(&obs,1001.0f,0.0f,0.0f,50.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,dpc_flux_run_f32(&obs,-1001.0f,0.0f,0.0f,50.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,dpc_flux_run_f32(&obs,0.0f,101.0f,0.0f,50.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,dpc_flux_run_f32(&obs,0.0f,-101.0f,0.0f,50.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,dpc_flux_run_f32(&obs,0.0f,0.0f,101.0f,50.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,dpc_flux_run_f32(&obs,0.0f,0.0f,-101.0f,50.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,dpc_flux_run_f32(&obs,0.0f,0.0f,0.0f,10001.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,dpc_flux_run_f32(&obs,0.0f,0.0f,0.0f,-10001.0f));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE,dpc_flux_run_f32(&obs,-5.0f,0.0f,0.0f,-50.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_flux_run_f32(&obs,-5.0f,0.0f,0.0f,-50.0f));
    TEST_ASSERT_EQUAL_UINT32(1u,obs.valid);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f,0.1f,obs.flux);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE,dpc_flux_run_f32(&obs,0.0f,0.0f,0.0f,0.0f));
    TEST_ASSERT_EQUAL_UINT32(0u,obs.valid);
    TEST_ASSERT_EQUAL_INT(DPC_ERR_NUMERIC,dpc_flux_run_f32(&obs,100.0f,0.0f,0.0f,50.0f));
    TEST_ASSERT_EQUAL_UINT32(0u,obs.valid);
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_flux_run_f32(&obs,5.0f,0.0f,0.0f,50.0f));
}
void b6_state_fra(void)
{
    dpc_fra_f32_t fra;
    dpc_fra_result_f32_t result;
    const dpc_fra_cfg_f32_t cfg={1.0f,32u,1u};
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,dpc_fra_finish_f32(NULL,&result));
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_fra_init_f32(&fra,&cfg));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_PARAM,dpc_fra_finish_f32(&fra,NULL));
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE,dpc_fra_finish_f32(&fra,&result));
    uint16_t done=0u;
    for (uint16_t i=0u;i<32u;++i)
    {
        TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_fra_sample_checked_f32(&fra,0.1f,&done));
    }
    TEST_ASSERT_EQUAL_UINT16(1u,done);
    fra.response_sin=DPC_TEST_INF_F32;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_NUMERIC,dpc_fra_finish_f32(&fra,&result));
    TEST_ASSERT_FLOAT_WITHIN(0.0f,0.0f,result.real);
    dpc_fra_reset_f32(&fra);
    TEST_ASSERT_EQUAL_UINT32(0u,fra.count);
}
void b6_state_dsogi_pll(void)
{
    const dpc_dsogi_pll_cfg_f32_t cfg = {
        {0.0001f,30.0f,1000.0f,314.0f,200.0f,500.0f},1.0f,0.1f,0.1f,4u
    };
    dpc_dsogi_pll_f32_t pll;
    dpc_ab_f32_t ab={0.5f,0.0f};
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_dsogi_pll_init_f32(&pll,&cfg));
    pll.alpha.ready=0u;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE,dpc_dsogi_pll_run_f32(&pll,&ab));
    TEST_ASSERT_EQUAL_UINT16(0u,pll.valid);
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_dsogi_pll_init_f32(&pll,&cfg));
    pll.beta.ready=0u;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_STATE,dpc_dsogi_pll_run_f32(&pll,&ab));
    TEST_ASSERT_EQUAL_UINT16(0u,pll.valid);
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_dsogi_pll_init_f32(&pll,&cfg));
    const dpc_ab_f32_t zero={0.0f,0.0f};
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_dsogi_pll_run_f32(&pll,&zero));
    TEST_ASSERT_EQUAL_UINT16(0u,pll.valid);
}
void b6_state_dob(void)
{
    const dpc_dob_cfg_f32_t cfg={0.8f,0.2f,0.5f,0.2f,2.0f};
    dpc_dob_f32_t dob;
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_dob_init_f32(&dob,&cfg));
    dob.xhat=5000000.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_dob_run_f32(&dob,0.0f,0.0f));
    TEST_ASSERT_EQUAL_UINT16(0u,dob.valid);
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_dob_init_f32(&dob,&cfg));
    dob.xhat=-5000000.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_dob_run_f32(&dob,0.0f,0.0f));
    TEST_ASSERT_EQUAL_UINT16(0u,dob.valid);
}
void b6_state_ekf(void)
{
    dpc_ekf_f32_t ekf;
    const dpc_ekf_cfg_f32_t cfg={0.0001f,0.001f,50.0f,0.01f,10.0f};
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_ekf_init_f32(&ekf,&cfg));
    ekf.p11=-0.1f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_NUMERIC,dpc_ekf_run_f32(&ekf,0.1f));
    TEST_ASSERT_EQUAL_UINT16(0u,ekf.valid);
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_ekf_init_f32(&ekf,&cfg));
    ekf.p11=-0.005f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_NUMERIC,dpc_ekf_run_f32(&ekf,0.1f));
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_ekf_init_f32(&ekf,&cfg));
    ekf.p22=-1000.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_NUMERIC,dpc_ekf_run_f32(&ekf,0.1f));
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_ekf_init_f32(&ekf,&cfg));
    ekf.p12=10.0f; ekf.p22=100000.0f;
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_ekf_run_f32(&ekf,3.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.0f,10.0f,ekf.omega);
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_ekf_init_f32(&ekf,&cfg));
    ekf.p12=10.0f; ekf.p22=100000.0f;
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_ekf_run_f32(&ekf,6.1f));
    TEST_ASSERT_FLOAT_WITHIN(0.0f,-10.0f,ekf.omega);
}
void b6_state_luenberger(void)
{
    const dpc_luenberger_cfg_f32_t cfg=
        {0.9f,0.0f,0.0f,0.8f,0.1f,0.1f,1.0f,0.0f,0.5f,0.0f};
    dpc_luenberger_f32_t obj;
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_luenberger_init_f32(&obj,&cfg));
    obj.x1=3000000.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_luenberger_run_f32(&obj,0.0f,0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_luenberger_init_f32(&obj,&cfg));
    obj.x1=-3000000.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_luenberger_run_f32(&obj,0.0f,0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_luenberger_init_f32(&obj,&cfg));
    obj.x2=2000000.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_luenberger_run_f32(&obj,0.0f,0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_luenberger_init_f32(&obj,&cfg));
    obj.x2=-2000000.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_RANGE,dpc_luenberger_run_f32(&obj,0.0f,0.0f));
}
void b6_state_relay_tune(void)
{
    const dpc_relay_tune_cfg_f32_t cfg={0.001f,0.1f,0.05f,2u,4u};
    dpc_relay_tune_f32_t relay;
    dpc_f32_t command=0.0f;
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_relay_tune_init_f32(&relay,&cfg));
    relay.done=1u;
    relay.half_cycles=relay.target_half;
    relay.total=200u;
    relay.min_y=1.0f;
    relay.max_y=1.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_NUMERIC,dpc_relay_tune_finish_f32(&relay));
    dpc_relay_tune_reset_f32(&relay);
    relay.ticks=10000000u;
    relay.started=2u;
    relay.max_y=-1.0f;
    relay.min_y=1.0f;
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_relay_tune_run_f32(&relay,0.0f,0.5f,&command));
    TEST_ASSERT_TRUE(relay.max_y >= 0.5f);
    relay.high=0u;
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_relay_tune_run_f32(&relay,0.0f,-0.5f,&command));
    TEST_ASSERT_TRUE(relay.min_y <= -0.5f);
}
void b6_state_sogi_fll(void)
{
    const dpc_sogi_fll_cfg_f32_t cfg={0.0001f,314.0f,250.0f,400.0f,1.0f,50.0f,0.1f};
    dpc_sogi_fll_f32_t fll;
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_sogi_fll_init_f32(&fll,&cfg));
    fll.alpha=10.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_NUMERIC,dpc_sogi_fll_run_f32(&fll,0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_sogi_fll_init_f32(&fll,&cfg));
    fll.alpha=-10.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_NUMERIC,dpc_sogi_fll_run_f32(&fll,0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_sogi_fll_init_f32(&fll,&cfg));
    fll.beta=10.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_NUMERIC,dpc_sogi_fll_run_f32(&fll,0.0f));
    TEST_ASSERT_EQUAL_INT(DPC_OK,dpc_sogi_fll_init_f32(&fll,&cfg));
    fll.beta=-10.0f;
    TEST_ASSERT_EQUAL_INT(DPC_ERR_NUMERIC,dpc_sogi_fll_run_f32(&fll,0.0f));
}
