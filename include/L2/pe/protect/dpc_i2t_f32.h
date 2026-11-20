/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_i2t_f32.h
 *  @brief 超额 I²t 热量积累、冷却及锁存保护。
 */
#ifndef DPC_I2T_F32_H
#define DPC_I2T_F32_H
#include "L0/core/dpc_types.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct
{
    dpc_f32_t limit_squared; /**< 额定电流平方 [A²]。 */
    dpc_f32_t ts;            /**< 采样周期 [s]。 */
    dpc_f32_t budget;        /**< 可用热量预算 [A²*s]。 */
    dpc_f32_t retention;     /**< 每拍冷却保留比例 [0,1]。 */
    dpc_f32_t heat;          /**< 已使用热预算 [A²*s]。 */
    uint16_t  tripped;       /**< 锁存过载标志。 */
} dpc_i2t_f32_t;

/** @brief 预配置热预算，额定电流 [0.01,1000] A。
 *  @param[out] i2t 失败清零。
 *  @param[in] rated [A]。
 *  @param[in] ts 采样 [s]，[1e-6,0.1]。
 *  @param[in] budget 最大积累 [A²*s]，[0.001,1e9]。
 *  @param[in] retention 每拍冷却保留比例 [0,1]。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_i2t_init_f32(dpc_i2t_f32_t *i2t, dpc_f32_t rated, dpc_f32_t ts,
                               dpc_f32_t budget, dpc_f32_t retention);

/** @brief 累加正超额 I² 积分并线性冷却，失效输入立即锁存。
 *  @param[in,out] i2t 已初始化独占实例。
 *  @param[in] current 有限电流 [A]，|current|≤1000。
 *  @return 0 未跳闸，1 跳闸；故障需显式 reset 才可解除。
 *  @note O(1) 且无除法；不替代逐周期硬件 OCP。
 */
uint16_t dpc_i2t_run_f32(dpc_i2t_f32_t *i2t, dpc_f32_t current);

/** @brief 应用停机确认后清除热量和锁存。
 *  @param[in,out] i2t 有效实例。
 */
void dpc_i2t_reset_f32(dpc_i2t_f32_t *i2t);
#ifdef __cplusplus
}
#endif
#endif
