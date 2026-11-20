/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_relay_tune_f32.h。 */
/** @file dpc_relay_tune_f64.h
 *  @brief 带滞回和周期资格的后台 relay-feedback 临界增益辨识。
 */
#ifndef DPC_RELAY_TUNE_F64_H
#define DPC_RELAY_TUNE_F64_H
#include "L0/core/dpc_types.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct
{
    dpc_f64_t ts;         /**< 采样间隔 [s]。 */
    dpc_f64_t amplitude;  /**< 注入扰动幅值 [执行单位]。 */
    dpc_f64_t hysteresis; /**< 输入误差切换滞回 [测量单位]。 */
    uint16_t cycles;      /**< 完整开关周期数 [2,32]。 */
    uint16_t min_dwell;   /**< 最小半周期 [拍]，范围 [4,4096]。 */
} dpc_relay_tune_cfg_f64_t;
typedef struct
{
    dpc_f64_t ts;         /**< 采样周期 [s]。 */
    dpc_f64_t amplitude;  /**< 施加的对称 relay 幅值。 */
    dpc_f64_t hysteresis; /**< 切换误差阈值。 */
    dpc_f64_t max_y;      /**< 记录测量最大值。 */
    dpc_f64_t min_y;      /**< 记录测量最小值。 */
    dpc_f64_t ku;         /**< 临界比例增益，完成后才有效。 */
    dpc_f64_t tu;         /**< 临界振荡周期 [s]。 */
    uint32_t ticks;       /**< 距上次实际切换的采样数。 */
    uint32_t total;       /**< 首次切换后计入的拍数。 */
    uint16_t half_cycles; /**< 已累计有效半周期数。 */
    uint16_t target_half; /**< 目标半周期数。 */
    uint16_t min_dwell;   /**< 最短切换间隔 [拍]。 */
    uint16_t high;        /**< 当前 relay 正/负相。 */
    uint16_t started;     /**< 0 未切换、1 丢弃初始半周期、2 计量。 */
    uint16_t ready;       /**< 初始化成功。 */
    uint16_t done;        /**< 已完成辨识且输出关断。 */
} dpc_relay_tune_f64_t;
/** @brief 初始化带滞回的闭环继电反馈试验。
 *  @param[out] tune 失败清零。
 *  @param[in] cfg 试验幅度 [1e-4,100]、时间和半周最小拍数。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 *  @note 仅 L3 安全管理允许试验时才可启用，不直接操作功率硬件。
 */
dpc_status_t dpc_relay_tune_init_f64(dpc_relay_tune_f64_t *tune,
                                      const dpc_relay_tune_cfg_f64_t *cfg);
/** @brief 根据测量与给定值施加带滞回 relay，并累计波峰波谷。
 *  @param[in,out] tune 有效独占状态。
 *  @param[in] reference 参考测量值 [-1e4,1e4]。
 *  @param[in] measured 同拍被控输出 [-1e4,1e4]。
 *  @param[out] command 软件注入请求，完成或异常为零。
 *  @return DPC_OK / DPC_ERR_RANGE / DPC_ERR_STATE。
 *  @note 固定 O(1) 快路径，无运行期除法；必须由 L3 限幅并安全仲裁。
 */
dpc_status_t dpc_relay_tune_run_f64(dpc_relay_tune_f64_t *tune, dpc_f64_t reference,
                                     dpc_f64_t measured, dpc_f64_t *command);
/** @brief 完成试验后求 Ku = 4h/(πa)，Tu = 2*T_half。
 *  @param[in,out] tune 必须采满整周期并且 a>0。
 *  @return DPC_OK / DPC_ERR_NUMERIC / DPC_ERR_STATE。
 *  @note 后台计算，除法不可直接用在快速 ISR。
 */
dpc_status_t dpc_relay_tune_finish_f64(dpc_relay_tune_f64_t *tune);
/** @brief 清试验数据，配置不变，下一次必须外部重新授权。
 *  @param[in,out] tune 有效实例。
 */
void dpc_relay_tune_reset_f64(dpc_relay_tune_f64_t *tune);
#ifdef __cplusplus
}
#endif
#endif
