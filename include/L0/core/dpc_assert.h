/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_assert.h
 *  @brief 捕获调试期编程错误。启用断言时由 BSP 提供回调。
 */
#ifndef DPC_ASSERT_H
#define DPC_ASSERT_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C"
{
#endif

#if DPC_CFG_DEBUG_ASSERT_LEVEL && !DPC_TARGET_CLA
    /**
 * @brief 报告断言失败，由用户实现。
 * @param[in] file 源文件名，以零结尾。
 * @param[in] line 源行号，取值大于 0。
 * @note 调用上下文为断言所在上下文。快速中断使用时，回调必须有界且可重入。
 */
    void dpc_assert_failed(const char *file, uint32_t line);

    DPC_STATIC_INLINE void dpc_assert_report(const char *file, uint32_t line)
    {
        dpc_assert_failed(file, line);
#if DPC_CFG_DEBUG_ASSERT_LEVEL == 2
        for (;;)
        {
            /* 二级断言需要停在故障现场，供调试器检查。 */
        }
#endif
    }

/* MISRA 偏离 DEV-03：宏需要保留调用点的行号，条件只求值一次。 */
#define DPC_ASSERT(condition) ((condition) ? (void)0 : dpc_assert_report(__FILE__, __LINE__))
#else
#define DPC_ASSERT(condition) ((void)0)
#endif

#ifdef __cplusplus
}
#endif
#endif
