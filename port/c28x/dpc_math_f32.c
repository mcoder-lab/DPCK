/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_math_f32.c
 *  @brief C28x TMU0 三角函数和平方根后端。
 */
#include "L0/core/dpc_math_backend.h"

dpc_f32_t dpc_port_sin_f32(dpc_f32_t angle)
{
    /* MISRA 偏离 DEV-04：SINPU 指令接收一圈为 1 的角度，输入接口为弧度。 */
    return __sinpuf32(angle * 0.15915494309189535f);
}

dpc_f32_t dpc_port_sqrt_f32(dpc_f32_t value)
{
    /* MISRA 偏离 DEV-04：选择 TMU 开方指令。 */
    return __sqrt(value);
}
