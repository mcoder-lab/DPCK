/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_version.c
 *  @brief 提供编译时配置的 SHA-256 标识供 BSP 核对。
 */
#include "L0/core/dpc_version.h"
#include "L0/core/dpc_config.h"

const char *dpc_config_hash(void)
{
    return DPC_CONFIG_SHA256;
}
