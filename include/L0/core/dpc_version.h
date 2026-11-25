/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_version.h
 *  @brief 库版本与构建配置标识。
 */
#ifndef DPC_VERSION_H
#define DPC_VERSION_H

#include <stdint.h>

#define DPC_VERSION_MAJOR 1
#define DPC_VERSION_MINOR 6
#define DPC_VERSION_PATCH 0

/* 版本码布局：[31:24] 保留为 0；[23:16] 主版本，[15:8] 次版本，[7:0] 修订。
 *  遵循语义化版本（SemVer）：主版本 1.x 内保持公开 C API 向后兼容；
 *  配置哈希单独标识 Kconfig 裁剪选项。
 */

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 获取编译进静态库的版本编号（非配置哈希）。
 * @return 0x00MMmmpp；MM、mm、pp 分别是主、次、修订版本。
 * @note 任意 CPU 上下文，常数时间、可重入；不依赖时钟或动态内存。
 */
uint32_t dpc_version_get(void);

/**
 * @brief 获取库对象的配置哈希。
 * @return 64 个十六进制字符及结尾零，静态只读存储。
 * @note 任意 CPU 上下文，常数时间，可重入。
 */
const char *dpc_config_hash(void);

#ifdef __cplusplus
}
#endif
#endif
