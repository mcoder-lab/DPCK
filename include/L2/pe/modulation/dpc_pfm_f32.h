/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_pfm_f32.h
 *  @brief 变频 PFM 命令平滑，实际定时器更新由 BSP 执行。
 */
#ifndef DPC_PFM_F32_H
#define DPC_PFM_F32_H
#include "L0/core/dpc_types.h"
#ifdef __cplusplus
extern "C" {
#endif

/** PFM 初始频率、允许频率及变化率。 */
typedef struct
{
    dpc_f32_t ts;        /**< 调用周期 [s]，范围 [1e-6,0.01]。 */
    dpc_f32_t initial;   /**< 初始频率 [Hz]。 */
    dpc_f32_t freq_min;  /**< 最低频率 [Hz]，范围 [100,500000)。 */
    dpc_f32_t freq_max;  /**< 最高频率 [Hz]，不超过 500000。 */
    dpc_f32_t slew;      /**< 最大频率变化率 [Hz/s]，范围 (0,1e8]。 */
} dpc_pfm_cfg_f32_t;

/** PFM 运行状态。 */
typedef struct
{
    dpc_f32_t frequency; /**< 当前频率 [Hz]。 */
    dpc_f32_t freq_min;  /**< 最低频率 [Hz]。 */
    dpc_f32_t freq_max;  /**< 最高频率 [Hz]。 */
    dpc_f32_t max_step;  /**< 每拍最大变化 [Hz]。 */
    uint32_t  ready;     /**< 初始化成功为 1。 */
} dpc_pfm_f32_t;

/** @brief 参数校验与频率速率离散化；失败清零实例。 */
dpc_status_t dpc_pfm_init_f32(dpc_pfm_f32_t *pfm, const dpc_pfm_cfg_f32_t *cfg);

/** @brief 频率命令插值一拍，无除法、无外部调用。
 *  @param[in,out] pfm 已初始化且由单一任务写入的实例。
 *  @param[in] requested 有界有限的目标频率 [Hz]。
 *  @return 新频率 [Hz]，永远位于配置限制内。
 */
dpc_f32_t dpc_pfm_run_f32(dpc_pfm_f32_t *pfm, dpc_f32_t requested);
#ifdef __cplusplus
}
#endif
#endif
