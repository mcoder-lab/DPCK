/* SPDX-License-Identifier: Apache-2.0 */
#ifndef DPC_TEST_FP_H
#define DPC_TEST_FP_H

#if defined(DPC_TEST_FLOAT_TRAPS)
#if defined(_WIN32) && (defined(_M_X64) || defined(__x86_64__))
#include <xmmintrin.h>
#else
#include <fenv.h>
#endif
#endif

static int dpc_test_enable_fp_traps(void)
{
#if defined(DPC_TEST_FLOAT_TRAPS)
#if defined(_WIN32) && (defined(_M_X64) || defined(__x86_64__))
    /* 在 SSE 路径解开无效、除零、溢出三个陷阱，清除已有异常标志。 */
    const unsigned int traps = _MM_MASK_INVALID | _MM_MASK_DIV_ZERO | _MM_MASK_OVERFLOW;
    _mm_setcsr(_mm_getcsr() & ~(traps | (unsigned int)_MM_EXCEPT_MASK));
#else
    if (feenableexcept(FE_INVALID | FE_DIVBYZERO | FE_OVERFLOW) == -1)
    {
        return 1;
    }
#endif
#endif
    return 0;
}

#endif
