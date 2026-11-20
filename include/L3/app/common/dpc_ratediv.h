/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_ratediv.h
 *  @brief 多速率任务分频器，支持相位错峰以降低快速中断最坏峰值。
 */
#ifndef DPC_RATEDIV_H
#define DPC_RATEDIV_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 最大允许分频比。 */
#define DPC_RATEDIV_MAX_PERIOD 1000000u

/** 分频器配置。 */
typedef struct
{
    uint32_t period;  /**< 分频周期（快环拍数），范围 [1, 1000000]。 */
    uint32_t phase;   /**< 初始相位偏移 [0, period)，用于多任务错峰触发。 */
} dpc_ratediv_cfg_t;

/** 分频器运行状态（单一写者）。 */
typedef struct
{
    uint32_t period;  /**< 生效分频周期。 */
    uint32_t counter; /**< 当前模计数器 [0, period)。 */
    uint32_t ticks;   /**< 累计触发次数，饱和计数。 */
    uint32_t ready;   /**< 初始化成功为 1。 */
} dpc_ratediv_t;

/** @brief 初始化多速率分频器；失败清零实例。
 *  @param[out] div 独占实例。
 *  @param[in] cfg 周期与初始错峰相位。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_ratediv_init(dpc_ratediv_t *div, const dpc_ratediv_cfg_t *cfg);

/** @brief 复位分频计数至指定相位并清零触发计数。
 *  @param[in,out] div 已初始化实例。
 *  @param[in] phase 新初始相位，范围 [0, period)。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_STATE / DPC_ERR_RANGE。
 */
dpc_status_t dpc_ratediv_reset(dpc_ratediv_t *div, uint32_t phase);

/** @brief 在快环每拍推进一次分频器。
 *  @param[in,out] div 独占实例；未初始化或空指针安全返回 0。
 *  @return 到达慢速节拍返回 1，其余返回 0。
 *  @note 快速中断 O(1) 执行，无除法与循环。
 */
uint32_t dpc_ratediv_step(dpc_ratediv_t *div);

#ifdef __cplusplus
}
#endif
#endif
