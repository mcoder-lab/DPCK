/* SPDX-License-Identifier: Apache-2.0 */
#ifndef DPC_TEST_NONFINITE_F32_H
#define DPC_TEST_NONFINITE_F32_H

#include "L0/core/dpc_types.h"
#include <string.h>

/* 测试直接装入 IEEE 754 字样。在 MSVC /fp:strict 下，标准库的 NAN 和 INFINITY
 * 宏可能在构造样本时执行会触发陷阱的浮点运算，导致测试未进入被测 API。
 */
static inline dpc_f32_t dpc_test_float_bits_f32(uint32_t bits)
{
    dpc_f32_t value;
    (void)memcpy(&value, &bits, sizeof(value));
    return value;
}

#define DPC_TEST_NAN_F32 (dpc_test_float_bits_f32(UINT32_C(0x7fc00000)))
#define DPC_TEST_INF_F32 (dpc_test_float_bits_f32(UINT32_C(0x7f800000)))
#define DPC_TEST_NEG_INF_F32 (dpc_test_float_bits_f32(UINT32_C(0xff800000)))

#endif
