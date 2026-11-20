/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_interp2d_f32.h。 */
/** @file dpc_interp2d_f64.h
 *  @brief CPU 等距只读二维表双线性插值。
 */
#ifndef DPC_INTERP2D_F64_H
#define DPC_INTERP2D_F64_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 二维表实例，数据顺序 value[y_index * nx + x_index]。 */
typedef struct
{
    const dpc_f64_t *values; /**< 只读有限值表，调用者保持生命周期。 */
    uint16_t         nx;     /**< x 方向点数 [个]，范围 [2,64]。 */
    uint16_t         ny;     /**< y 方向点数 [个]，范围 [2,64]。 */
    dpc_f64_t        x0;     /**< x 首点坐标。 */
    dpc_f64_t        y0;     /**< y 首点坐标。 */
    dpc_f64_t        xmax;   /**< x 末点坐标。 */
    dpc_f64_t        ymax;   /**< y 末点坐标。 */
    dpc_f64_t        inv_dx; /**< x 等距步长倒数。 */
    dpc_f64_t        inv_dy; /**< y 等距步长倒数。 */
} dpc_interp2d_f64_t;

/** @brief 检查二维表网格并初始化。
 *  @param[out] table 表实例，失败清零。
 *  @param[in] values 按行排列的 nx*ny 个有限值，绝对值 <= 0.5 DBL_MAX。
 *  @param[in] nx x 点数 [2,64]。
 *  @param[in] ny y 点数 [2,64]。
 *  @param[in] x0 首列坐标，有限。
 *  @param[in] dx x 正步长，至少 DBL_MIN。
 *  @param[in] y0 首行坐标，有限。
 *  @param[in] dy y 正步长，至少 DBL_MIN。
 *  @return DPC_OK、DPC_ERR_PARAM、DPC_ERR_RANGE。
 *  @note CPU 初始化最多检查 4096 个元素。
 */
dpc_status_t dpc_interp2d_init_f64(dpc_interp2d_f64_t *table, const dpc_f64_t *values,
                                    uint16_t nx, uint16_t ny, dpc_f64_t x0,
                                    dpc_f64_t dx, dpc_f64_t y0, dpc_f64_t dy);

/** @brief 双线性插值，超范围按各轴端点钳制。
 *  @param[in] table 已初始化的二维只读表。
 *  @param[in] x 有限查询坐标；非有限时按 x0 处理。
 *  @param[in] y 有限查询坐标；非有限时按 y0 处理。
 *  @return 按 values 单位的插值结果。
 *  @note CPU/快环常数复杂度，运行时无除法。
 */
dpc_f64_t dpc_interp2d_run_f64(const dpc_interp2d_f64_t *table, dpc_f64_t x, dpc_f64_t y);

#ifdef __cplusplus
}
#endif
#endif
