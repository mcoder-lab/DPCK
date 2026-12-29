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

/** 非等间距升序一维表；初始化后坐标、值和倒数间距均只读。 */
typedef struct
{
    const dpc_f64_t *x;        /**< 严格递增坐标，点数至少 2。 */
    const dpc_f64_t *values;   /**< 有限表值，与 x 等长。 */
    const dpc_f64_t *inv_dx;   /**< 预计算段倒数间距，长度 count-1。 */
    uint32_t         count;    /**< 点数 [个]，范围 [2,65536]。 */
} dpc_interp1d_irregular_f64_t;

/** @brief 初始化非等间距线性插值表。
 *  @param[out] table 实例；失败清零。
 *  @param[in] x 严格升序有限坐标，值在 ±0.25 DBL_MAX 范围内。
 *  @param[in] values 有限表值，绝对值不大于 0.5 DBL_MAX。
 *  @param[out] inv_dx 调用者提供的计算空间，至少 count-1 个元素。
 *  @param[in] count 点数 [个]，范围 [2,65536]。
 *  @return DPC_OK、DPC_ERR_PARAM、DPC_ERR_RANGE。
 *  @note CPU 初始化，最多 65536 次检查，成功后数组不得修改。
 */
dpc_status_t dpc_interp1d_irregular_init_f64(dpc_interp1d_irregular_f64_t *table,
                                               const dpc_f64_t *x, const dpc_f64_t *values,
                                               dpc_f64_t *inv_dx, uint32_t count);

/** @brief 非等间距表线性插值，范围外钳至最近端点。
 *  @param[in] table 成功初始化的只读实例。
 *  @param[in] x 有限查询点；非有限查询退回首点。
 *  @return 与 values 同单位的结果。
 *  @note CPU 快速路径，无除法；最多 16 次二分比较，有界。
 */
dpc_f64_t dpc_interp1d_irregular_run_f64(const dpc_interp1d_irregular_f64_t *table, dpc_f64_t x);

/** @brief 连续采样的非等间距插值。命中上次区间或左右相邻区间时跳过二分查找。
 *  @param[in] table 成功初始化的只读实例。
 *  @param[in] x 查询点，钳位和非有限值处理同普通接口。
 *  @param[in,out] segment 每个采样流独立持有的段下标，首次置零。越界下标自动回退，空指针禁用缓存。
 *  @return 与普通非等间距查询相同的插值结果。
 *  @note 跨多段时最多执行 16 次二分比较。缓存不得与表存储重叠。
 */
dpc_f64_t dpc_interp1d_irregular_cached_f64(const dpc_interp1d_irregular_f64_t *table, dpc_f64_t x,
                                           uint32_t *segment);

#ifdef __cplusplus
}
#endif
#endif
