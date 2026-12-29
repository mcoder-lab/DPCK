/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_energy_f32.h。 */
/** @file dpc_energy_f64.h
 *  @brief 有功功率按拍累积有符号电能，按幅值排序补偿舍入误差。
 */
#ifndef DPC_ENERGY_F64_H
#define DPC_ENERGY_F64_H
#include "L0/core/dpc_types.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct
{
    dpc_f64_t ts;             /**< 采样周期 [s]。 */
    dpc_f64_t joule;          /**< 累计电能 [J]，正/负功率可相互抵消。 */
    dpc_f64_t compensation;   /**< 舍入补偿 [J]，扩展值为 joule - compensation。 */
    uint16_t  saturated;      /**< 计量限幅事件锁存。 */
} dpc_energy_f64_t;

/** @brief 初始化电能积分，失败清零。
 *  @param[out] energy 计量实例。
 *  @param[in] ts 有限时间步 [1e-6,0.1] s。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_energy_init_f64(dpc_energy_f64_t *energy, dpc_f64_t ts);

/** @brief 单拍累加 P*ts，|P|≤1e6 W，电能限制 ±1e9 J。
 *  @param[in,out] energy 运行状态。
 *  @param[in] power 有限有功功率 [W]。
 *  @return DPC_OK / DPC_ERR_RANGE / DPC_ERR_STATE；限幅后置 saturated。
 *  @note 无循环、无除法。恰好达到边界不置位，越界后允许反向积分，锁存由 reset 清除。
 */
dpc_status_t dpc_energy_run_f64(dpc_energy_f64_t *energy, dpc_f64_t power);

/** @brief 慢速读取有符号瓦时。
 *  @param[in] energy 有效计量实例。
 *  @return 有符号能量 [Wh]。
 */
dpc_f64_t dpc_energy_wh_f64(const dpc_energy_f64_t *energy);

/** @brief 清除电能与补偿，不改变 Ts。
 *  @param[in,out] energy 有效实例。
 */
void dpc_energy_reset_f64(dpc_energy_f64_t *energy);

/** 双向分计。两侧均保存非负电量，可分别用 dpc_energy_wh_f64 读取。 */
typedef struct
{
    dpc_energy_f64_t forward; /**< 正功率累计量。 */
    dpc_energy_f64_t reverse; /**< 负功率绝对值累计量。 */
} dpc_energy_split_f64_t;

/** @brief 同时初始化两个方向，ts 单位为秒，范围及状态码同 dpc_energy_init_f64。 */
dpc_status_t dpc_energy_split_init_f64(dpc_energy_split_f64_t *meter, dpc_f64_t ts);

/** @brief 更新有符号有功功率 [W]。正负零均不计量。
 *  @param[in,out] meter 已初始化的独占实例。
 *  @param[in] power 有限功率，绝对值不超过 1e6 W。
 *  @return DPC_OK、DPC_ERR_STATE 或 DPC_ERR_RANGE。非法输入不写状态。
 *  @note 单拍最多一次积分，无循环、无除法。单侧超过 1e9 J 时钳位并锁存，另一侧仍可用。
 */
dpc_status_t dpc_energy_split_run_f64(dpc_energy_split_f64_t *meter, dpc_f64_t power);

/** @brief 双向分计的乘积补偿更新，保留单拍功率乘采样周期的舍入残差。
 *  @param[in,out] meter 已初始化的独占实例。
 *  @param[in] power 有限有功功率 [W]，绝对值不超过 1e6。
 *  @return 同 dpc_energy_split_run_f64，限幅判定包含乘积残差。
 *  @note 无循环、无除法。需要严格浮点运算，不能修正采样周期量化或下溢。
 */
dpc_status_t dpc_energy_split_precise_f64(dpc_energy_split_f64_t *meter, dpc_f64_t power);

/** @brief 读取正向减反向的补偿净电量 [J]。任一侧饱和后仅代表已记录的差额。
 *  @param[in] meter 有效且由调用方同步的实例。
 *  @return 有符号净电量。
 */
dpc_f64_t dpc_energy_split_net_f64(const dpc_energy_split_f64_t *meter);

/** @brief 同时清零两侧电量、补偿和饱和标志，保留采样周期。传入有效实例。 */
void dpc_energy_split_reset_f64(dpc_energy_split_f64_t *meter);

#ifdef __cplusplus
}
#endif
#endif
