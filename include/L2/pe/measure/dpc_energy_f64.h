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
    dpc_f64_t ts;           /**< 采样周期 [s]。 */
    dpc_f64_t joule;        /**< 累计电能 [J]，正/负功率可相互抵消。 */
    dpc_f64_t compensation; /**< 舍入补偿 [J]，扩展值为 joule - compensation。 */
    uint16_t  saturated;    /**< 计量限幅事件锁存。 */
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
#ifdef __cplusplus
}
#endif
#endif
