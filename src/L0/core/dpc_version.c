/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_version.c
 *  @brief 提供编译时配置的 SHA-256 标识供 BSP 核对。
 */
#include "L0/core/dpc_version.h"
#include "L0/core/dpc_config.h"
#include "L0/core/dpc_compiler.h"

DPC_STATIC_ASSERT(DPC_VERSION_MAJOR >= 0 && DPC_VERSION_MAJOR <= 255, dpc_version_major_fits);
DPC_STATIC_ASSERT(DPC_VERSION_MINOR >= 0 && DPC_VERSION_MINOR <= 255, dpc_version_minor_fits);
DPC_STATIC_ASSERT(DPC_VERSION_PATCH >= 0 && DPC_VERSION_PATCH <= 255, dpc_version_patch_fits);

uint32_t dpc_version_get(void)
{
    return ((uint32_t)DPC_VERSION_MAJOR << 16u) | ((uint32_t)DPC_VERSION_MINOR << 8u) |
           (uint32_t)DPC_VERSION_PATCH;
}

const char *dpc_config_hash(void)
{
    return DPC_CONFIG_SHA256;
}
