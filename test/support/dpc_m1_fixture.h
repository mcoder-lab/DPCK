/* SPDX-License-Identifier: Apache-2.0 */
/* 便于在主机、QEMU 和目标板共享可复现的离散控制器参数。 */
#ifndef DPC_M1_FIXTURE_H
#define DPC_M1_FIXTURE_H

#include "dpck.h"

#define DPC_TEST_M1_TS 0.00005f
#define DPC_TEST_M1_SPEED_TS 0.001f

#if DPC_CFG_APP_MC_FOC
static const dpc_mc_foc_cfg_f32_t dpc_test_motor_config = {
    {
        {1.8f, 270.0f, DPC_TEST_M1_TS, -48.0f, 48.0f},
        {2.25f, 270.0f, DPC_TEST_M1_TS, -48.0f, 48.0f},
        0.002f,
        0.0025f,
        0.04f,
        0.02f,
        0.002f,
        0.3f,
    },
    {0.18f, 4.0f, DPC_TEST_M1_SPEED_TS, -8.0f, 8.0f},
    {4096u, 0u, 4u, 1},
    0.003f,
    400.0f,
    13.0f,
    18.0f,
    60.0f,
};
#endif

#if DPC_CFG_APP_BUCK
static const dpc_buck_cfg_f32_t dpc_test_buck_config = {
    DPC_BUCK_VOLTAGE_MODE,
    DPC_TEST_M1_TS,
    240.0f,
    8.0f,
    35.0f,
    15.0f,
    13.0f,
    {{0.01225f, -0.012f, 0.0f}, {-1.0f, 0.0f}, 0.0f, 0.95f},
    {0.65f, 48.0f, DPC_TEST_M1_TS, 0.0f, 11.0f},
    {0.045f, 36.0f, DPC_TEST_M1_TS, 0.0f, 0.95f},
};
#endif

#endif
