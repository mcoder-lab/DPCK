/* SPDX-License-Identifier: Apache-2.0 */
/** @file test_dpc_pi_generated.c
 *  @brief 验证生成的 f64 文件能独立编译和执行，作为 M0 生成器测试。
 */
#include "L2/ctrl/controller/dpc_pi_f64.h"

int main(void)
{
    dpc_pi_f64_t           pi;
    const dpc_pi_cfg_f64_t cfg = {0.5, 1.0, 0.125, -1.0, 1.0};

    if (dpc_pi_init_f64(&pi, &cfg) != DPC_OK)
    {
        return 1;
    }
    const dpc_f64_t result = dpc_pi_run_f64(&pi, 0.5);
    return ((result >= 0.312499999999) && (result <= 0.312500000001)) ? 0 : 1;
}
