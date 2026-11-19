/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_m1_sil_main.c
 *  @brief 运行三个固定步长闭环并打印验收码。
 */
#include "dpc_m1_sil.h"
#include "dpc_test_fp.h"
#include "L3/app/power/dcdc/dpc_buck_f32.h"
#include <stdio.h>

int main(void)
{
    if (dpc_test_enable_fp_traps() != 0)
    {
        return 1;
    }
    const uint32_t voltage = dpc_test_m1_buck_sil(DPC_BUCK_VOLTAGE_MODE);
    const uint32_t current = dpc_test_m1_buck_sil(DPC_BUCK_CURRENT_MODE);
    const uint32_t motor   = dpc_test_m1_foc_sil();
    printf("Buck voltage-mode: %lu\nBuck current-mode: %lu\nEncoder PMSM FOC: %lu\n", (unsigned long)voltage,
           (unsigned long)current, (unsigned long)motor);
    return (voltage == 0u && current == 0u && motor == 0u) ? 0 : 1;
}
