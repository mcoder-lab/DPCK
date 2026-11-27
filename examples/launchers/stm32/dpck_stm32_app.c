/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_stm32_app.c
 *  @brief ARM Cortex-M / STM32 统一薄启动壳实现（委托至 examples/apps/ 的 dpck_app_* 契约）。
 */
#include "dpck_stm32_app.h"
#include "dpc_app_iface.h"

dpc_status_t dpck_stm32_init(void)
{
    (void)dpc_version_get();
    (void)dpc_config_hash();
    return dpck_app_init();
}

DPC_RAMFUNC dpc_f32_t dpck_stm32_fast_isr(dpc_f32_t ref, dpc_f32_t fbk, uint32_t *faults_out)
{
    return dpck_app_fast_step(ref, fbk, faults_out);
}
