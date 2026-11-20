/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_repetitive_f32.h。 */
/** @file dpc_repetitive_f64.h
 *  @brief 周期记忆重复误差补偿，最多 64 个周期槽。
 */
#ifndef DPC_REPETITIVE_F64_H
#define DPC_REPETITIVE_F64_H
#include "L0/core/dpc_types.h"
#ifdef __cplusplus
extern "C" {
#endif
#define DPC_REPETITIVE_MAX_POINTS 64u
typedef struct
{
    dpc_f64_t learning;                          /**< 错误注入增益 [0,1]。 */
    dpc_f64_t leak;                              /**< 历史衰减 [0,1) 。 */
    dpc_f64_t out_min;                           /**< 补偿量下界 [-1000,1000]。 */
    dpc_f64_t out_max;                           /**< 补偿量上界 [-1000,1000]。 */
    uint16_t  window;                            /**< 固定周期点数 [2,64]。 */
} dpc_repetitive_cfg_f64_t;
typedef struct
{
    dpc_f64_t memory[DPC_REPETITIVE_MAX_POINTS]; /**< 环形历史补偿。 */
    dpc_repetitive_cfg_f64_t cfg;                /**< 经验证配置。 */
    uint16_t index;                              /**< 当前周期槽位。 */
} dpc_repetitive_f64_t;

/** @brief 绑定周期延迟和学习系数；失败清零。
 *  @param[out] control 实例。
 *  @param[in] cfg 有界窗口、增益和限幅。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_repetitive_init_f64(dpc_repetitive_f64_t *control,
                                     const dpc_repetitive_cfg_f64_t *cfg);

/** @brief 对当前相位取上一周期补偿并学习新误差。
 *  @param[in,out] control 已初始化实例。
 *  @param[in] error 有限误差，幅值≤1000。
 *  @return 限幅补偿值（不是执行器绝对控制命令）。
 *  @note 快路径 O(1) 与窗口长度无关；必须与固定周期相位同步。
 */
dpc_f64_t dpc_repetitive_run_f64(dpc_repetitive_f64_t *control, dpc_f64_t error);

/** @brief 清零全部 64 个历史槽。
 *  @param[in,out] control 已初始化实例。
 *  @note CPU 模式转换阶段调用，非实时运行环。
 */
void dpc_repetitive_reset_f64(dpc_repetitive_f64_t *control);
#ifdef __cplusplus
}
#endif
#endif
