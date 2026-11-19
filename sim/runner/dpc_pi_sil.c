/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_pi_sil.c
 *  @brief 确定步长 PI 闭环，验证 M0 的同源 C 算法和对象仿真入口。
 */
#include "L2/ctrl/controller/dpc_pi.h"
#include <stdio.h>
#include <string.h>

int main(int argc, char *argv[])
{
    const dpc_pi_cfg_f32_t cfg   = {1.5f, 15.0f, 0.001f, -1.5f, 1.5f};
    const int              check = (argc == 2 && strcmp(argv[1], "--check") == 0);
    dpc_pi_f32_t           pi;
    dpc_f32_t              plant = 0.0f;
    dpc_f32_t              peak  = 0.0f;

    if (dpc_pi_init_f32(&pi, &cfg) != DPC_OK)
    {
        return 1;
    }
    if (!check)
    {
        puts("step,reference,measurement,demand");
    }
    for (uint32_t step = 0u; step < 1000u; ++step)
    {
        const dpc_f32_t reference = (step >= 50u) ? 1.0f : 0.0f;
        const dpc_f32_t demand    = dpc_pi_run_f32(&pi, reference - plant);
        if (!check)
        {
            printf("%lu,%.7g,%.7g,%.7g\n", (unsigned long)step, (double)reference, (double)plant,
                   (double)demand);
        }
        /* 一阶单位增益对象，时间常数 0.1 s；用本拍命令更新下一拍状态。 */
        plant += 0.01f * (demand - plant);
        if (plant > peak)
        {
            peak = plant;
        }
    }
    return ((plant > 0.995f) && (plant < 1.005f) && (peak < 1.05f)) ? 0 : 1;
}
