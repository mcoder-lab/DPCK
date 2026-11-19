/* SPDX-License-Identifier: Apache-2.0 */
/** @file bench_dpc_pi.c
 *  @brief 主机对未饱和 PI 的批量时钟基准。
 */
#include "L2/ctrl/controller/dpc_pi.h"
#include <stdio.h>
#include <time.h>

int main(void)
{
    const dpc_pi_cfg_f32_t cfg   = {0.5f, 1.0f, 0.125f, -1.0f, 1.0f};
    const uint32_t         pairs = 5000000u;
    dpc_pi_f32_t           pi;
    if (dpc_pi_init_f32(&pi, &cfg) != DPC_OK)
    {
        return 1;
    }

    const clock_t start = clock();
    for (uint32_t index = 0u; index < pairs; ++index)
    {
        (void)dpc_pi_run_f32(&pi, 0.25f);
        (void)dpc_pi_run_f32(&pi, -0.25f);
    }
    const clock_t end = clock();
    if (start == (clock_t)-1 || end <= start)
    {
        return 1;
    }
    const double ns =
        ((double)(end - start) * 1.0e9) / ((double)CLOCKS_PER_SEC * (double)pairs * 2.0);
    printf("PI host: %.2f ns/step, steps=%lu, output=%.8g\n", ns, (unsigned long)(2u * pairs),
           (double)pi.out);
    return 0;
}
