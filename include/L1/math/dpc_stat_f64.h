/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_stat_f32.h。 */
/** @file dpc_stat_f64.h
 *  @brief CPU 在线统计：Welford 均值、总体方差与极值。
 */
#ifndef DPC_STAT_F64_H
#define DPC_STAT_F64_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 在线统计上限，避免计数溢出并确保工作量有界。 */
#define DPC_STAT_MAX_COUNT_F64 1000000u
/** 有限输入幅值上限，确保平方累加不会溢出。 */
#define DPC_STAT_MAX_SAMPLE_F64 1000000.0

/** Welford 统计实例，单写者更新。 */
typedef struct
{
    uint32_t  count;          /**< 有效样本数 [个]，0 至 1e6。 */
    dpc_f64_t mean;           /**< 在线均值，原输入单位。 */
    dpc_f64_t m2;             /**< 中心离差平方和，原单位平方。 */
    dpc_f64_t min;            /**< 历史最小值，原单位。 */
    dpc_f64_t max;            /**< 历史最大值，原单位。 */
} dpc_stat_f64_t;

/** 可选补偿统计，保留原实例布局。均值的低位可用于扣除已知直流偏置。 */
typedef struct
{
    dpc_stat_f64_t stats;     /**< 计数、均值、中心离差平方和及极值。 */
    dpc_f64_t      mean_tail; /**< 真实均值估计为 stats.mean + mean_tail。 */
    dpc_f64_t      m2_tail;   /**< 平方和的舍入残差。 */
} dpc_stat_compensated_f64_t;

/** @brief 清零补偿统计及全部残差。空指针返回 DPC_ERR_PARAM。 */
dpc_status_t dpc_stat_compensated_init_f64(dpc_stat_compensated_f64_t *stat);

/** @brief 大直流偏置与小纹波的补偿 Welford 更新。
 *  @param[in,out] stat 已初始化的补偿统计实例，失败时保持原状。
 *  @param[in] sample 有限样本，幅值和样本数限制与普通统计相同。
 *  @return DPC_OK、DPC_ERR_PARAM 或 DPC_ERR_RANGE。
 *  @note 后台路径，无循环，含一次除法。用 dpc_stat_variance_f64(&stat->stats, &v) 读取总体方差。
 */
dpc_status_t dpc_stat_compensated_update_f64(dpc_stat_compensated_f64_t *stat, dpc_f64_t sample);

/** @brief 清零统计实例。
 *  @param[out] stat 实例，不得为 NULL。
 *  @return DPC_OK 或 DPC_ERR_PARAM。
 *  @note CPU 初始化/复位，恒定时间。
 */
dpc_status_t dpc_stat_init_f64(dpc_stat_f64_t *stat);

/** @brief 增加一个有限样本，采用 Welford 在线方差。
 *  @param[in,out] stat 已初始化统计实例。
 *  @param[in] sample 有限输入，幅值不超过 1e6。
 *  @return DPC_OK、DPC_ERR_PARAM 或 DPC_ERR_RANGE。
 *  @note CPU 慢速/后台路径，常数工作量，含一次除法。
 */
dpc_status_t dpc_stat_update_f64(dpc_stat_f64_t *stat, dpc_f64_t sample);

/** @brief 读取总体方差（除以有效样本数）。
 *  @param[in] stat 已初始化的统计实例，count>0。
 *  @param[out] variance 结果，单位为样本单位平方；失败归零。
 *  @return DPC_OK 或 DPC_ERR_PARAM。
 *  @note CPU 慢速路径，单写者周期边界读取。
 */
dpc_status_t dpc_stat_variance_f64(const dpc_stat_f64_t *stat, dpc_f64_t *variance);

#ifdef __cplusplus
}
#endif
#endif
