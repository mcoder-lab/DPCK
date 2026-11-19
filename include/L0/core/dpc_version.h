/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_version.h
 *  @brief 库版本与构建配置标识。
 */
#ifndef DPC_VERSION_H
#define DPC_VERSION_H

#define DPC_VERSION_MAJOR 0
#define DPC_VERSION_MINOR 1
#define DPC_VERSION_PATCH 0

#ifdef __cplusplus
extern "C"
{
#endif

    /**
 * @brief 获取库对象的配置哈希。
 * @return 64 个十六进制字符及结尾零，静态只读存储。
 * @note 任意上下文，常数时间，可重入。
 */
    const char *dpc_config_hash(void);

#ifdef __cplusplus
}
#endif
#endif
