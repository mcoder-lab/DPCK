/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_overmod_f32.h。 */
/** @file dpc_overmod_f64.h
 *  @brief 三相两电平 Holtz 双模空间矢量过调制（线性区→模式 I→模式 II→六步）。
 */
#ifndef DPC_OVERMOD_F64_H
#define DPC_OVERMOD_F64_H

#include "L1/math/dpc_basic_f64.h"
#include "L1/math/dpc_angle_f64.h"
#include "L1/math/dpc_trig_f64.h"
#include "L1/math/dpc_fastmath_f64.h"
#include "L1/dsp/dpc_transform_f64.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 过调制工作区域编号。 */
#define DPC_OVERMOD_LINEAR 0u
#define DPC_OVERMOD_MODE1 1u
#define DPC_OVERMOD_MODE2 2u
#define DPC_OVERMOD_SIXSTEP 3u

/** 线性调制上限 MI_LIN = π/(2√3) 与模式 I/II 分界 MI_12 = (√3/2)ln(3)。 */
#define DPC_OVERMOD_MI_LINEAR_F64 0.9068996821171089
#define DPC_OVERMOD_MI_MODE12_F64 0.9514261508963461

/** 过调制配置。 */
typedef struct
{
    dpc_f64_t max_mi;       /**< 最大允许调制比 [-]，范围 [0.9069, 1.0]。 */
    uint16_t  enable_mode2; /**< 允许进入模式 II 与六步为 1，仅限模式 I 为 0。 */
    uint16_t  reserved;     /**< 保留对齐字段，应置 0。 */
} dpc_overmod_cfg_f64_t;

/** 过调制只读实例。 */
typedef struct
{
    dpc_f64_t max_mi;       /**< 生效最大调制比 [-]。 */
    uint16_t  enable_mode2; /**< 模式 II 使能标志。 */
    uint16_t  ready;        /**< 初始化成功为 1。 */
} dpc_overmod_f64_t;

/** 过调制单拍输出。 */
typedef struct
{
    dpc_ab_f64_t out;       /**< 六边形内有界 αβ 电压命令 [-]，可直接送 SVPWM。 */
    dpc_f64_t    mi;        /**< 生效调制比（相对六步基波 2/π）[-]，范围 [0, 1]。 */
    uint16_t     region;    /**< 区域：LINEAR / MODE1 / MODE2 / SIXSTEP。 */
    uint16_t     reserved;  /**< 对齐保留位，固定为 0。 */
} dpc_overmod_out_f64_t;

/** @brief 初始化双模过调制器；失败清零实例。
 *  @param[out] om 独占实例。
 *  @param[in] cfg 调制比上限与模式 II 使能配置。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_overmod_init_f64(dpc_overmod_f64_t *om, const dpc_overmod_cfg_f64_t *cfg);

/** @brief 执行一拍 Holtz 双模空间矢量过调制。
 *  @param[in] om 已初始化实例。
 *  @param[in] request Vdc 归一化 αβ 命令 [-]，有限且 |alpha|,|beta| ≤ 2。
 *  @param[out] result 修正后的六边形内 αβ 命令与区域标志；失败清零。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_STATE / DPC_ERR_RANGE。
 *  @note CPU 路径，含 hypot/atan2/cos 及固定 17 点查表，无迭代循环；不用于 CLA。
 */
dpc_status_t dpc_overmod_run_f64(const dpc_overmod_f64_t *om, const dpc_ab_f64_t *request,
                                 dpc_overmod_out_f64_t *result);

#ifdef __cplusplus
}
#endif
#endif
