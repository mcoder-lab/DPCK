/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_pfm_f32.h。 */
/** @file dpc_pfm_f64.h
 *  @brief 变频 PFM 命令平滑、复位与周期换算，实际定时器更新由 BSP 执行。
 */
#ifndef DPC_PFM_F64_H
#define DPC_PFM_F64_H
#include "L0/core/dpc_types.h"
#ifdef __cplusplus
extern "C" {
#endif

/** PFM 初始频率、允许频率及变化率。 */
typedef struct
{
    dpc_f64_t ts;        /**< 调用周期 [s]，范围 [1e-6,0.01]。 */
    dpc_f64_t initial;   /**< 初始频率 [Hz]。 */
    dpc_f64_t freq_min;  /**< 最低频率 [Hz]，范围 [100,500000)。 */
    dpc_f64_t freq_max;  /**< 最高频率 [Hz]，不超过 500000。 */
    dpc_f64_t slew;      /**< 最大频率变化率 [Hz/s]，范围 (0,1e8]。 */
} dpc_pfm_cfg_f64_t;

/** PFM 运行状态。 */
typedef struct
{
    dpc_f64_t frequency; /**< 当前频率 [Hz]。 */
    dpc_f64_t freq_min;  /**< 最低频率 [Hz]。 */
    dpc_f64_t freq_max;  /**< 最高频率 [Hz]。 */
    dpc_f64_t max_step;  /**< 每拍最大变化 [Hz]。 */
    uint32_t  ready;     /**< 初始化成功为 1。 */
} dpc_pfm_f64_t;

/** @brief 参数校验与频率速率离散化；失败清零实例。 */
dpc_status_t dpc_pfm_init_f64(dpc_pfm_f64_t *pfm, const dpc_pfm_cfg_f64_t *cfg);

/** @brief 频率命令插值一拍，无除法、无外部调用。
 *  @param[in,out] pfm 已初始化且由单一任务写入的实例。
 *  @param[in] requested 有界有限的目标频率 [Hz]；非有限输入保持当前安全频率。
 *  @return 新频率 [Hz]，未初始化返回 0，正常运行位于配置限制内。
 */
dpc_f64_t dpc_pfm_run_f64(dpc_pfm_f64_t *pfm, dpc_f64_t requested);

/** @brief 将当前频率复位到指定合法值（如 LLC 软启动高频点）。
 *  @param[in,out] pfm 已初始化独占实例。
 *  @param[in] frequency 目标初始频率 [Hz]，有限且位于 [freq_min, freq_max]。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_STATE / DPC_ERR_RANGE。
 */
dpc_status_t dpc_pfm_reset_f64(dpc_pfm_f64_t *pfm, dpc_f64_t frequency);

/** @brief 带输入校验的 PFM 推进，同时输出开关频率与对应开关周期。
 *  @param[in,out] pfm 已初始化独占实例。
 *  @param[in] requested 目标频率 [Hz]，有限。
 *  @param[out] freq_out 限幅限速后的频率 [Hz]，失败清零。
 *  @param[out] period_out 对应开关周期 1/freq_out [s]，失败清零。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_STATE。
 *  @note 含一次双精度除法；定时器影子重载与死区由 BSP 实现。
 */
dpc_status_t dpc_pfm_step_f64(dpc_pfm_f64_t *pfm, dpc_f64_t requested, dpc_f64_t *freq_out, dpc_f64_t *period_out);

#ifdef __cplusplus
}
#endif
#endif
