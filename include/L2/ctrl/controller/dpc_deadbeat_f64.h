/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_deadbeat_f32.h。 */
/** @file dpc_deadbeat_f64.h
 *  @brief 一阶离散对象无差拍反馈：x'=a*x+b*u。
 */
#ifndef DPC_DEADBEAT_F64_H
#define DPC_DEADBEAT_F64_H
#include "L0/core/dpc_types.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct
{
    dpc_f64_t a;       /**< 一阶状态系数 [-1,1]。 */
    dpc_f64_t b;       /**< 输入增益，|b|∈[1e-3,1000]。 */
    dpc_f64_t out_min; /**< 输出下界 [-1e6,1e6]。 */
    dpc_f64_t out_max; /**< 输出上界，严格更大。 */
} dpc_deadbeat_cfg_f64_t;
typedef struct
{
    dpc_f64_t a;       /**< 离散状态系数。 */
    dpc_f64_t inv_b;   /**< 预计算输入增益倒数。 */
    dpc_f64_t out_min; /**< 有效输出下界。 */
    dpc_f64_t out_max; /**< 有效输出上界。 */
    dpc_f64_t last;    /**< 上次输出命令。 */
} dpc_deadbeat_f64_t;

/** @brief 初始化一阶对象逆模型。
 *  @param[out] ctrl 失败清零。
 *  @param[in] cfg 需要实测估计的离散对象参数。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_deadbeat_init_f64(dpc_deadbeat_f64_t *ctrl,
                                   const dpc_deadbeat_cfg_f64_t *cfg);

/** @brief 无差拍预测的单拍输出。
 *  @param[in,out] ctrl 有效独占实例。
 *  @param[in] goal 下一采样拍的有限目标，幅值≤1000。
 *  @param[in] measurement 当前有限状态，幅值≤1000。
 *  @return 限幅命令，模型失配/执行器限幅可能造成跟踪误差。
 *  @note 常数时间、无除法。
 */
dpc_f64_t dpc_deadbeat_run_f64(dpc_deadbeat_f64_t *ctrl, dpc_f64_t goal,
                               dpc_f64_t measurement);
#ifdef __cplusplus
}
#endif
#endif
