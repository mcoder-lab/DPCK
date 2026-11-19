/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_interp1d_f32.h。 */
/** @file dpc_interp1d_f64.h
 *  @brief 等距只读表的一维线性插值。
 */
#ifndef DPC_INTERP1D_F64_H
#define DPC_INTERP1D_F64_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 等距表实例。表存储由调用方持有且初始化后只读。 */
typedef struct
{
    const dpc_f64_t *values;   /**< 等距表，至少两个有限值。 */
    uint32_t         count;    /**< 表长度 [点]，范围 [2, 65536]。 */
    dpc_f64_t        x0;       /**< 首点坐标，单位同查询值。 */
    dpc_f64_t        x_last;   /**< 末点坐标，单位同查询值。 */
    dpc_f64_t        inv_step; /**< 查询坐标间距的倒数，有限且 > 0。 */
} dpc_interp1d_f64_t;

/** @brief 配置等距表。
 *  @param[out] table 实例；失败置为空表。
 *  @param[in] values 有限表值数组，生命周期覆盖实例使用期。
 *  @param[in] count 表长 [点]。
 *  @param[in] x0 首点坐标。
 *  @param[in] step 正间距，单位同 x0。
 *  @return 状态码。
 *  @note 仅初始化阶段，可重入，最多扫描 65536 点。
 */
dpc_status_t dpc_interp1d_init_f64(dpc_interp1d_f64_t *table, const dpc_f64_t *values, uint32_t count, dpc_f64_t x0,
                                   dpc_f64_t step);

/** @brief 线性插值，表外取最近端点。
 *  @param[in] table 成功初始化的只读实例。
 *  @param[in] x 有限查询坐标。
 *  @return 同表值单位的结果。非有限查询退回首点。
 *  @note 快速环，可重入，常数复杂度。
 */
dpc_f64_t dpc_interp1d_run_f64(const dpc_interp1d_f64_t *table, dpc_f64_t x);

#ifdef __cplusplus
}
#endif
#endif
