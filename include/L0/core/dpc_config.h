/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_config.h
 *  @brief 库的唯一配置入口；由构建系统提供生成头的包含目录。
 */
#ifndef DPC_CONFIG_H
#define DPC_CONFIG_H

#if defined(__has_include)
#if !__has_include("L0/core/dpc_autoconf.h")
#error "Generate L0/core/dpc_autoconf.h with tools/kconfig/dpc_kconfig.py"
#endif
#endif

#include "L0/core/dpc_autoconf.h"
#include "L0/core/dpc_config_check.h"

#endif
