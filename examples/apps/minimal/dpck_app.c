/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_app.c
 *  @brief 空白最小可运行骨架（零外部 SDK 依赖，可选内置 PI 自检）。
 *  @details 遵循 dpc_app_iface.h 契约，可直接导出到 Host / STM32 / TI F28377S / Xilinx Zynq-7000。
 */
#include "dpc_app_iface.h"
#include <stddef.h>

#if DPC_CFG_MOD_PI
static dpc_pi_f32_t s_pi;
#endif

dpc_status_t dpck_app_init(void)
{
#if DPC_CFG_MOD_PI
    const dpc_pi_cfg_f32_t cfg = {0.5f, 200.0f, 1.0e-4f, -1.0f, 1.0f};
    return dpc_pi_init_f32(&s_pi, &cfg);
#else
    return DPC_OK;
#endif
}

dpc_f32_t dpck_app_fast_step(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    if (faults_out != NULL)
    {
        *faults_out = 0u;
    }
    /* [BSP HOOK] 在此处接入您自己的 ADC 采样、控制环路与 PWM 更新逻辑 */
#if DPC_CFG_MOD_PI
    const dpc_f32_t target = (ref > 0.0f) ? ref : 1.0f;
    return dpc_pi_run_f32(&s_pi, target - fbk);
#else
    (void)ref;
    (void)fbk;
    return 0.0f;
#endif
}

const char *dpck_app_title(void)
{
    return "DPCK_MINIMAL";
}
