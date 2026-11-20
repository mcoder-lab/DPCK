/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_types.h
 *  @brief 统一 ABI 对外数值类型和状态码。
 */
#ifndef DPC_TYPES_H
#define DPC_TYPES_H

#include "L0/core/dpc_compiler.h"
#include <float.h>
#include <stdint.h>

typedef float   dpc_f32_t;
typedef int16_t dpc_q15_t;
typedef int32_t dpc_q31_t;
typedef int16_t dpc_status_t;

#define DPC_OK ((dpc_status_t)0)
#define DPC_ERR_PARAM ((dpc_status_t)-1)
#define DPC_ERR_RANGE ((dpc_status_t)-2)
#define DPC_ERR_STATE ((dpc_status_t)-3)
#define DPC_ERR_NUMERIC ((dpc_status_t)-4)

/* 本库只支持 8/16 位最小寻址单元；不把 sizeof 的结果误当字节。 */
DPC_STATIC_ASSERT((CHAR_BIT == 8) || (CHAR_BIT == 16), dpc_requires_char_8_or_16_bits);
DPC_STATIC_ASSERT(sizeof(dpc_q15_t) * CHAR_BIT == 16, dpc_q15_requires_16_bits);
DPC_STATIC_ASSERT(sizeof(dpc_q31_t) * CHAR_BIT == 32, dpc_q31_requires_32_bits);
DPC_STATIC_ASSERT(sizeof(dpc_status_t) * CHAR_BIT == 16, dpc_status_requires_16_bits);
DPC_STATIC_ASSERT(sizeof(uint32_t) * CHAR_BIT == 32, dpc_uint32_requires_32_bits);

/* C28x 的最小寻址单元是 16 位，按位宽检查 CPU 和 CLA 的浮点表示。 */
DPC_STATIC_ASSERT(sizeof(dpc_f32_t) * CHAR_BIT == 32 && FLT_RADIX == 2 && FLT_MANT_DIG == 24 && FLT_MAX_EXP == 128,
                  dpc_f32_requires_binary32);

#if !DPC_TARGET_CLA
typedef double dpc_f64_t;
DPC_STATIC_ASSERT(sizeof(dpc_f64_t) * CHAR_BIT == 64 && DBL_MANT_DIG == 53 && DBL_MAX_EXP == 1024,
                  dpc_f64_requires_binary64);
#endif

#endif
