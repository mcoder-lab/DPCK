/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_test_assert.c
 *  @brief 测试用断言回调。调试器可在 dpc_assert_failed 上设断点。
 */
#include "L0/core/dpc_assert.h"

#if DPC_CFG_DEBUG_ASSERT_LEVEL && !DPC_TARGET_CLA
#if DPC_CFG_PLATFORM_HOST
#include <stdlib.h>
#endif

void dpc_assert_failed(const char *file, uint32_t line)
{
    DPC_UNUSED(file);
    DPC_UNUSED(line);
#if DPC_CFG_PLATFORM_HOST
    abort();
#else
    for (;;)
    {
        /* 板测停机，供调试器读取调用点。QEMU 由驱动脚本超时判失败。 */
    }
#endif
}
#else
typedef uint16_t dpc_test_assert_disabled_t;
#endif
