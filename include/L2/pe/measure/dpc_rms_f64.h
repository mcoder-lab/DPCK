/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_rms_f32.h。 */
/** @file dpc_rms_f64.h
 *  @brief 双精度平方均值指数估计；平方根在慢速读取时计算。
 */
#ifndef DPC_RMS_F64_H
#define DPC_RMS_F64_H

#include "L1/dsp/dpc_lpf1_f64.h"
#include "L0/core/dpc_math_backend_f64.h"

#ifdef __cplusplus
extern "C" {
#endif

/** RMS 状态，内部以平方输入单位存储均值。 */
typedef struct
{
    dpc_lpf1_f64_t square;              /**< 平方信号的低通状态。 */
} dpc_rms_f64_t;

#if !DPC_TARGET_CLA
/** @brief 用后向欧拉配置指数平方均值。
 *  @param[out] rms 实例；失败后状态清零。
 *  @param[in] ts 采样周期 [s]，正有限。
 *  @param[in] tau 平滑时间常数 [s]，正有限；不是固定整周期 RMS。
 *  @return 状态码。
 *  @note 初始化/后台，可重入。
 */
dpc_status_t dpc_rms_init_f64(dpc_rms_f64_t *rms, dpc_f64_t ts, dpc_f64_t tau);

/** @brief 读取当前 RMS（平方根只在调用读取函数时执行）。
 *  @param[in] rms 有效且由调用方同步的实例。
 *  @return RMS [输入单位]，非负。
 *  @note 慢速/后台执行，不要求在 CLA 上调用。
 */
dpc_f64_t dpc_rms_value_f64(const dpc_rms_f64_t *rms);
#endif

/** @brief 更新单拍平方值，不求平方根。
 *  @param[in,out] rms 已初始化的独占实例。
 *  @param[in] input 有限样本，绝对值不大于 1e6；乘积必须可表示。
 *  @note 快速环，无除法及动态分配，仅 CPU 双精度执行。
 */
DPC_FORCE_INLINE void dpc_rms_update_f64(dpc_rms_f64_t *rms, dpc_f64_t input)
{
    (void)dpc_lpf1_run_f64(&rms->square, input * input);
}


#define DPC_RMS_MAX_WINDOW 64u
#define DPC_RMS_MAX_CYCLE 4096u

/** @brief 计算原始样本块去除块均值后的交流有效值。
 *  @param[in] samples 只读有符号样本，绝对值不超过 1e6，计算期间保持不变。
 *  @param[in] count 样本数 [1,64]。
 *  @param[out] value 交流 RMS，与输入同单位，不与输入重叠。失败时若非空则置零。
 *  @return DPC_OK、DPC_ERR_PARAM（空指针）或 DPC_ERR_RANGE（长度或样本非法）。
 *  @note 后台两遍扫描，常量额外空间。恒定输入返回零。
 */
dpc_status_t dpc_rms_ac_block_f64(const dpc_f64_t *samples, uint16_t count, dpc_f64_t *value);

/** 滑动窗 RMS：固定 1–64 样本，严格不把填充期当作整窗口。 */
typedef struct
{
    dpc_f64_t ring[DPC_RMS_MAX_WINDOW]; /**< 每拍的样本平方。 */
    dpc_f64_t square_sum;               /**< 滚动平方和估计，可能有抵消误差。请用读取接口取得 RMS。 */
    dpc_f64_t inv_window;               /**< 窗口长度倒数。 */
    uint16_t  window;                   /**< 窗口 [1,64]。 */
    uint16_t  count;                    /**< 已填样本数。 */
    uint16_t  index;                    /**< 环位置。 */
} dpc_rms_window_f64_t;

/** 同步周期 RMS：由上层提供真实整周期最后一拍标志。 */
typedef struct
{
    dpc_f64_t square_sum;               /**< 当前周期平方积分离散和。 */
    dpc_f64_t mean;                     /**< 最近完整周期平方均值。 */
    uint16_t  count;                    /**< 当前周期采样数 [0,4096]。 */
    uint16_t  ready;                    /**< 完整周期可读。 */
} dpc_rms_cycle_f64_t;

/** @brief 初始化滑动 RMS 环。
 *  @param[out] rms 失败清零。
 *  @param[in] window 固定窗口样本数 [1,64]。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_rms_window_init_f64(dpc_rms_window_f64_t *rms, uint16_t window);

/** @brief 更新固定窗一拍平方值。
 *  @param[in,out] rms 有效独占实例。
 *  @param[in] sample 有限输入，绝对值≤1e6。
 *  @return DPC_OK / DPC_ERR_STATE / DPC_ERR_RANGE。
 *  @note 固定时间，无除法及平方根。
 */
dpc_status_t dpc_rms_window_push_f64(dpc_rms_window_f64_t *rms, dpc_f64_t sample);

/** @brief 取填充完整的滑窗 RMS。
 *  @param[in] rms 有效实例。
 *  @param[out] value 实际 RMS，未填满返回零。
 *  @note 慢环读取，重新汇总最多 64 个平方值，读取期间不得并发更新。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_STATE。
 */
dpc_status_t dpc_rms_window_read_f64(const dpc_rms_window_f64_t *rms, dpc_f64_t *value);

/** @brief 读取含直流分量的滑窗峰值因数 max(|x|) / RMS。
 *  @param[in] rms 已填满的滑窗，读取期间不得并发写入。
 *  @param[out] factor 无量纲，失败时若非空则置零。
 *  @return DPC_OK，空输出返回 DPC_ERR_PARAM，窗口无效或未满返回 DPC_ERR_STATE，
 *          全部平方值为零时返回 DPC_ERR_RANGE。
 *  @note 慢环读取，最多两遍扫描 64 个平方值，不改变窗口。平方下溢后无法恢复原幅值。
 */
dpc_status_t dpc_rms_window_crest_f64(const dpc_rms_window_f64_t *rms, dpc_f64_t *factor);

/** @brief 清除滑窗全部状态但保留窗长。
 *  @param[in,out] rms 有效实例。
 */
void dpc_rms_window_reset_f64(dpc_rms_window_f64_t *rms);

/** @brief 清除同步周期状态。
 *  @param[out] rms 完整归零。
 *  @return DPC_OK / DPC_ERR_PARAM。
 */
dpc_status_t dpc_rms_cycle_init_f64(dpc_rms_cycle_f64_t *rms);

/** @brief 按拍采集，is_end 非零表示这一拍为整周期最后一拍。
 *  @param[in,out] rms 有效独占实例。
 *  @param[in] sample 有限输入幅值≤1e6。
 *  @param[in] is_end 上层经过同步资格判定的周期结束标志。
 *  @return DPC_OK / DPC_ERR_STATE / DPC_ERR_RANGE。
 *  @note 每周期要求 [4,4096] 样本；失锁必须重新初始化。
 */
dpc_status_t dpc_rms_cycle_push_f64(dpc_rms_cycle_f64_t *rms, dpc_f64_t sample, uint16_t is_end);

/** @brief 读取最近完整同步周期 RMS。
 *  @param[in] rms 有效实例。
 *  @param[out] value 完整周期的 RMS，未就绪归零。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_STATE。
 */
dpc_status_t dpc_rms_cycle_read_f64(const dpc_rms_cycle_f64_t *rms, dpc_f64_t *value);

#ifdef __cplusplus
}
#endif
#endif
