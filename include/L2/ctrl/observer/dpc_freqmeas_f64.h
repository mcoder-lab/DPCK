/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_freqmeas_f32.h。 */
/** @file dpc_freqmeas_f64.h
 *  @brief 滞回过零周期频率测量，明确丢脉冲/超时资格。
 */
#ifndef DPC_FREQMEAS_F64_H
#define DPC_FREQMEAS_F64_H
#include "L0/core/dpc_types.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct
{
    dpc_f64_t ts;         /**< 采样间隔 [s]。 */
    dpc_f64_t hysteresis; /**< 零交越滞回绝对值 [输入单位]。 */
    dpc_f64_t min_hz;     /**< 允许基波最小频率 [Hz]。 */
    dpc_f64_t max_hz;     /**< 允许基波最大频率 [Hz]。 */
    uint32_t timeout;     /**< 丢周期超时样本数量 [拍]。 */
} dpc_freqmeas_cfg_f64_t;
typedef struct
{
    dpc_f64_t inv_ts;     /**< 每秒采样拍数 [Hz]。 */
    dpc_f64_t hysteresis; /**< 滞回值 [输入单位]。 */
    dpc_f64_t min_hz;     /**< 可测频率最小值 [Hz]。 */
    dpc_f64_t max_hz;     /**< 可测频率最大值 [Hz]。 */
    dpc_f64_t hz;         /**< 最近完整周期 [Hz]。 */
    uint32_t timeout;     /**< 丢周期超时计数门限。 */
    uint32_t ticks;       /**< 从上次上升交越所历经拍数。 */
    uint16_t positive;    /**< 1 已确认正侧，0 已确认负侧。 */
    uint16_t started;     /**< 已接收第一上升过零。 */
    uint16_t valid;       /**< 最新频率在允许范围且未超时。 */
    uint16_t ready;       /**< 配置完毕。 */
} dpc_freqmeas_f64_t;
/** @brief 初始化软件过零周期测频。
 *  @param[out] freq 独占实例，失败归零。
 *  @param[in] cfg 采样周期 [1e-6,0.01] s，频率 [1,1000] Hz，正滞回。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_freqmeas_init_f64(dpc_freqmeas_f64_t *freq, const dpc_freqmeas_cfg_f64_t *cfg);
/** @brief 单拍进零交越状态，过零时计算 f=1/(ticks*Ts)。
 *  @param[in,out] freq 已初始化实例。
 *  @param[in] sample 有限输入，范围 [-1e6,1e6]。
 *  @return DPC_OK / DPC_ERR_STATE / DPC_ERR_RANGE。
 *  @note 非过零拍 O(1) 无除法；过零拍一次除法，需定时预算。
 */
dpc_status_t dpc_freqmeas_run_f64(dpc_freqmeas_f64_t *freq, dpc_f64_t sample);
/** @brief 清除历史和资格，不改变配置。
 *  @param[in,out] freq 已初始化实例。
 */
void dpc_freqmeas_reset_f64(dpc_freqmeas_f64_t *freq);
#ifdef __cplusplus
}
#endif
#endif
