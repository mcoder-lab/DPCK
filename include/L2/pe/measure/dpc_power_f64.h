/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_power_f32.h。 */
/** @file dpc_power_f64.h
 *  @brief 单相电压/电流的有功、视在功率和功率因数估计。
 */
#ifndef DPC_POWER_F64_H
#define DPC_POWER_F64_H

#include "L1/dsp/dpc_lpf1_f64.h"
#include "L0/core/dpc_math_backend_f64.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 单相指数平均功率状态，输入单位 V 和 A。 */
typedef struct
{
    dpc_lpf1_f64_t p;       /**< 有功瞬时乘积的平滑状态 [W]。 */
    dpc_lpf1_f64_t v2;      /**< 电压平方均值 [V²]。 */
    dpc_lpf1_f64_t i2;      /**< 电流平方均值 [A²]。 */
} dpc_power_f64_t;

/** 功率读取快照。 */
typedef struct
{
    dpc_f64_t active;       /**< 有功功率 [W]，允许负值。 */
    dpc_f64_t apparent;     /**< 视在功率 [VA]，非负。 */
    dpc_f64_t power_factor; /**< 有功/视在功率 [-]，范围 [-1,1]。 */
    dpc_f64_t v_rms;        /**< 电压 RMS [V]。 */
    dpc_f64_t i_rms;        /**< 电流 RMS [A]。 */
} dpc_power_out_f64_t;

#if !DPC_TARGET_CLA
/** @brief 配置三路使用相同采样周期的指数均值。
 *  @param[out] power 实例，失败时清零。
 *  @param[in] ts 采样周期 [s]，正有限。
 *  @param[in] tau 滤波时间常数 [s]，正有限。
 *  @return 状态码。
 *  @note 初始化阶段。
 */
dpc_status_t dpc_power_init_f64(dpc_power_f64_t *power, dpc_f64_t ts, dpc_f64_t tau);

/** @brief 读取单相平均功率，平方根和除法只在这里执行。
 *  @param[in] power 已初始化且快环未同时写入的实例。
 *  @param[out] out 电压、电流和功率估计，零视在功率时 PF 为零。
 *  @note 慢速/后台。指数平均结果不是精确整周期积分。
 */
void dpc_power_read_f64(const dpc_power_f64_t *power, dpc_power_out_f64_t *out);
#endif

/** @brief 更新同拍电压电流样本。
 *  @param[in,out] power 独占实例。
 *  @param[in] voltage 有限电压 [V]，绝对值不大于 1e6。
 *  @param[in] current 有限电流 [A]，绝对值不大于 1e6。
 *  @note 快速环，常数时间，不求根、不除法；仅 CPU 双精度执行。
 */
DPC_FORCE_INLINE void dpc_power_update_f64(dpc_power_f64_t *power, dpc_f64_t voltage, dpc_f64_t current)
{
    (void)dpc_lpf1_run_f64(&power->p, voltage * current);
    (void)dpc_lpf1_run_f64(&power->v2, voltage * voltage);
    (void)dpc_lpf1_run_f64(&power->i2, current * current);
}


/** @brief 三相瞬时 p/q 的指数平均，单相旧 dpc_power API 保持不变。
 *  @note αβ 瞬时无功是 p-q 理论量，不等于所有不平衡/谐波条件下的基波无功。
 */
typedef struct
{
    dpc_lpf1_f64_t p;       /**< 三相瞬时有功总和 [W]。 */
    dpc_lpf1_f64_t q;       /**< αβ 瞬时无功 [var]。 */
    dpc_lpf1_f64_t v2;      /**< 三相电压平方和 [V²]。 */
    dpc_lpf1_f64_t i2;      /**< 三相电流平方和 [A²]。 */
} dpc_power_abc_f64_t;

typedef struct
{
    dpc_f64_t active;       /**< 三相有功 [W]。 */
    dpc_f64_t reactive;     /**< 三相瞬时无功指数平均 [var]。 */
    dpc_f64_t apparent;     /**< 三相视在功率 [VA]。 */
    dpc_f64_t power_factor; /**< 真功率因数 [-1,1]。 */
} dpc_power_abc_out_f64_t;

/** @brief 初始化三相 p/q 与电压电流平方均值。
 *  @param[out] power 失败清零。
 *  @param[in] ts 采样时间 [s]，正有限。
 *  @param[in] tau 平滑常数 [s]，正有限。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_power_abc_init_f64(dpc_power_abc_f64_t *power, dpc_f64_t ts, dpc_f64_t tau);

/** @brief 输入三相同步电压与电流采样，内部实现等幅 Clarke。
 *  @param[in,out] power 有效独占实例。
 *  @param[in] voltage 相电压三元素 [V]，每相幅值≤1e6。
 *  @param[in] current 相电流三元素 [A]，每相幅值≤1e6。
 *  @note 快路径固定乘加、不调用平方根或除法，要求值有限。
 */
void dpc_power_abc_update_f64(dpc_power_abc_f64_t *power,
                               const dpc_f64_t voltage[3], const dpc_f64_t current[3]);

/** @brief 读取三相总功率平均值。
 *  @param[in] power 未并发写入的有效实例。
 *  @param[out] out 有功、无功、视在、功率因数的有限快照。
 *  @note 后台 sqrt/除法；零视在功率时 PF 为零。
 */
void dpc_power_abc_read_f64(const dpc_power_abc_f64_t *power, dpc_power_abc_out_f64_t *out);

#ifdef __cplusplus
}
#endif
#endif
