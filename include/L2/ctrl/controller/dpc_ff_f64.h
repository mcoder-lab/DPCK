/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_ff_f32.h。 */
/** @file dpc_ff_f64.h
 *  @brief 三通道线性前馈及输出安全限幅。
 */
#ifndef DPC_FF_F64_H
#define DPC_FF_F64_H
#include "L0/core/dpc_types.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    dpc_f64_t gain_ref;   /**< 参考增益 [0,1000]。 */
    dpc_f64_t gain_vel;   /**< 参考一阶导数增益 [-1000,1000]。 */
    dpc_f64_t gain_acc;   /**< 参考二阶导数增益 [-1000,1000]。 */
    dpc_f64_t bias;       /**< 固定偏置 [-1e6,1e6]。 */
    dpc_f64_t out_min;    /**< 施加输出下界 [-1e6,1e6]。 */
    dpc_f64_t out_max;    /**< 施加输出上界，严格更大。 */
} dpc_ff_cfg_f64_t;

typedef struct
{
    dpc_ff_cfg_f64_t cfg; /**< 有效的前馈参数。 */
} dpc_ff_f64_t;

/** @brief 配置前馈。
 *  @param[out] ff 实例，失败清零。
 *  @param[in] cfg 有限系数及严格输出上下界。
 *  @return DPC_OK、DPC_ERR_PARAM 或 DPC_ERR_RANGE。
 */
dpc_status_t dpc_ff_init_f64(dpc_ff_f64_t *ff, const dpc_ff_cfg_f64_t *cfg);

/** @brief 计算 u=kr*r+kv*rdot+ka*rddot+b 并限幅。
 *  @param[in] ff 已初始化实例。
 *  @param[in] reference 有限参考，幅值≤1000。
 *  @param[in] velocity 有限导数，幅值≤1000。
 *  @param[in] acceleration 有限二阶导数，幅值≤1000。
 *  @return 被限制的前馈输出。
 *  @note 固定乘加数，调用方承担控制器混合后的总限幅。
 */
dpc_f64_t dpc_ff_run_f64(const dpc_ff_f64_t *ff, dpc_f64_t reference,
                         dpc_f64_t velocity, dpc_f64_t acceleration);

#ifdef __cplusplus
}
#endif
#endif
