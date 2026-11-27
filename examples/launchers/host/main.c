/* SPDX-License-Identifier: Apache-2.0 */
/** @file main.c
 *  @brief DPCK PC Host 统一控制台启动入口（调用 examples/apps/ 中的 dpck_app_* 契约）。
 */
#include "dpc_app_iface.h"
#include <stdio.h>

int main(void)
{
    printf("==================================================\n");
    printf("  DPCK Host Example: %s\n", dpck_app_title());
    printf("  DPCK Version     : 0x%08lX (cfg %s)\n",
           (unsigned long)dpc_version_get(), dpc_config_hash());
    printf("==================================================\n");

    if (dpck_app_init() != DPC_OK)
    {
        fprintf(stderr, "[ERROR] dpck_app_init() failed!\n");
        return 1;
    }

    dpc_f32_t fbk    = 0.0f;
    dpc_f32_t u      = 0.0f;
    uint32_t  faults = 0u;
    for (uint32_t tick = 0u; tick < 400u; ++tick)
    {
        u = dpck_app_fast_step(0.0f, fbk, &faults);
        fbk += 0.05f * (12.0f - fbk);
    }

    printf("[OK] Completed 400 fast-loop steps | last_out=%.4f | faults=0x%08lX\n",
           (double)u, (unsigned long)faults);
    return 0;
}
