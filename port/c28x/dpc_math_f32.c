/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_math_f32.c
 *  @brief C28x TMU0 三角函数和平方根后端。
 */
#include "L0/core/dpc_math_backend.h"
#include <math.h>

dpc_f32_t dpc_port_sin_f32(dpc_f32_t angle)
{
    /* MISRA 偏离 DEV-04：SINPU 指令接收一圈为 1 的角度，输入接口为弧度。 */
    return __sinpuf32(angle * 0.15915494309189535f);
}

dpc_f32_t dpc_port_cos_f32(dpc_f32_t angle)
{
    /* MISRA 偏离 DEV-04：COSPU 指令直接计算余弦，输入接口为弧度。 */
    return __cospuf32(angle * 0.15915494309189535f);
}

dpc_f32_t dpc_port_atan2_f32(dpc_f32_t y, dpc_f32_t x)
{
    /* 低频 CPU 反正切以编译器数学库为参考，不进入 CLA 热循环。 */
    return atan2f(y, x);
}

dpc_f32_t dpc_port_sqrt_f32(dpc_f32_t value)
{
    /* MISRA 偏离 DEV-04：选择 TMU 开方指令。 */
    return __sqrt(value);
}
