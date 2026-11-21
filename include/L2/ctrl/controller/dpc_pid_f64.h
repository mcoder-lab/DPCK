/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_pid_f32.h。 */
/** @file dpc_pid_f64.h
 *  @brief 2DOF PID，测量值微分、滤波及条件积分。
 */
#ifndef DPC_PID_F64_H
#define DPC_PID_F64_H
#include "L0/core/dpc_types.h"
#ifdef __cplusplus
extern "C" {
#endif

/** @brief 连续域 2DOF PID 配置。 */
typedef struct
{
    dpc_f64_t kp;            /**< 比例增益，[0,1e6]。 */
    dpc_f64_t ki;            /**< 积分增益 [1/s]，[0,1e6]。 */
    dpc_f64_t kd;            /**< 微分增益 [s]，[0,1e6]。 */
    dpc_f64_t beta;          /**< 比例参考权重，[0,1]。 */
    dpc_f64_t ts;            /**< 采样时间 [s]，[1e-6,1]。 */
    dpc_f64_t tau_d;         /**< 微分滤波时间常数 [s]，[1e-6,10]。 */
    dpc_f64_t out_min;       /**< 输出下界，≥-1e6。 */
    dpc_f64_t out_max;       /**< 输出上界，≤1e6。 */
} dpc_pid_cfg_f64_t;

/** @brief 独占的离散 PID 状态，全部成员由 init 维护。 */
typedef struct
{
    dpc_f64_t kp;            /**< 比例增益。 */
    dpc_f64_t beta;          /**< 参考权重。 */
    dpc_f64_t ki_ts;         /**< 单拍积分增益。 */
    dpc_f64_t derivative_a;  /**< 微分延时滤波系数。 */
    dpc_f64_t derivative_b;  /**< 测量差分微分系数。 */
    dpc_f64_t out_min;       /**< 输出下界。 */
    dpc_f64_t out_max;       /**< 输出上界。 */
    dpc_f64_t integral;      /**< 当前积分状态。 */
    dpc_f64_t derivative;    /**< 当前微分输出状态。 */
    dpc_f64_t previous;      /**< 上拍测量值。 */
    dpc_f64_t output;        /**< 上拍输出。 */
    uint16_t  frozen;        /**< 1 表示禁止积分。 */
    uint16_t  track_pending; /**< 跟踪后的第一拍积分保持。 */
} dpc_pid_f64_t;

/** @brief 初始化 PID，失败清零。
 *  @param[out] pid 独占实例。
 *  @param[in] cfg 有限且满足结构体约束的参数。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 *  @note CPU 配置路径含除法；运行周期必须等于 ts。
 */
dpc_status_t dpc_pid_init_f64(dpc_pid_f64_t *pid, const dpc_pid_cfg_f64_t *cfg);

/** @brief 无扰在线更新 2DOF PID 增益与限幅，保留积分、微分和历史状态。
 *  @param[in,out] pid 已初始化实例；失败时保持原配置与状态不变。
 *  @param[in] cfg 新的连续域参数。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_pid_update_cfg_f64(dpc_pid_f64_t *pid, const dpc_pid_cfg_f64_t *cfg);

/** @brief 快速运行二自由度 PID。
 *  @param[in,out] pid 已初始化独占实例。
 *  @param[in] reference 有限参考，幅值≤1000。
 *  @param[in] measurement 有限测量，幅值≤1000。
 *  @return 饱和输出；要求调用者保证运行参数有效。
 *  @note 无除法、无动态循环、无三角函数。
 */
dpc_f64_t dpc_pid_run_f64(dpc_pid_f64_t *pid, dpc_f64_t reference, dpc_f64_t measurement);

/** @brief 为目标施加输出预装积分状态，无扰切换。
 *  @param[in,out] pid 已初始化实例。
 *  @param[in] reference 当前有效参考。
 *  @param[in] measurement 当前有效测量。
 *  @param[in] applied 已施加有限输出，限制到配置区间。
 *  @note CPU/同步边界调用。下一拍在测量不变时微分为零且跳过一次积分。
 */
void dpc_pid_track_f64(dpc_pid_f64_t *pid, dpc_f64_t reference, dpc_f64_t measurement,
                       dpc_f64_t applied);

/** @brief 启停积分更新。
 *  @param[in,out] pid 已初始化实例。
 *  @param[in] frozen 0 继续积分，非零冻结。
 */
void dpc_pid_freeze_f64(dpc_pid_f64_t *pid, uint16_t frozen);

#ifdef __cplusplus
}
#endif
#endif
