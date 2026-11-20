/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_dither_f32.h。 */
/** @file dpc_dither_f64.h
 *  @brief 开关频率展频抖动调制（确定性三角波与有界 xorshift32 伪随机）。
 */
#ifndef DPC_DITHER_F64_H
#define DPC_DITHER_F64_H

#include "L1/math/dpc_basic_f64.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 频率展频模式：周期三角波与确定性伪随机序列。 */
#define DPC_DITHER_TRIANGLE 0u
#define DPC_DITHER_PRBS 1u

/** 开关频率展频配置。 */
typedef struct
{
    dpc_f64_t f_nom;           /**< 标称开关频率 [Hz]，范围 [100, 500000]。 */
    dpc_f64_t depth;           /**< 单边相对展频深度 [-]，范围 (0, 0.1]。 */
    dpc_f64_t f_min;           /**< 允许最低频率 [Hz]，≥ 100 且 ≤ f_nom。 */
    dpc_f64_t f_max;           /**< 允许最高频率 [Hz]，≤ 500000 且 ≥ f_nom。 */
    uint32_t  half_period;     /**< 三角波半周期拍数，范围 [1, 10000]。 */
    uint32_t  seed;            /**< PRBS 初始种子，PRBS 模式下必须非零。 */
    uint16_t  mode;            /**< DPC_DITHER_TRIANGLE 或 DPC_DITHER_PRBS。 */
    uint16_t  reserved;        /**< 保留对齐字段，应置 0。 */
} dpc_dither_cfg_f64_t;

/** 开关频率展频运行状态。 */
typedef struct
{
    dpc_f64_t f_nom;           /**< 标称开关频率 [Hz]。 */
    dpc_f64_t span;            /**< 单边频偏幅值 f_nom * depth [Hz]。 */
    dpc_f64_t inv_half_period; /**< 1 / half_period [-]。 */
    dpc_f64_t f_min;           /**< 频率下限 [Hz]。 */
    dpc_f64_t f_max;           /**< 频率上限 [Hz]。 */
    dpc_f64_t frequency;       /**< 最近一次输出频率 [Hz]。 */
    uint32_t  half_period;     /**< 三角波半周期拍数。 */
    uint32_t  step;            /**< 整数相位计数 [0, 2*half_period)，无浮点漂移。 */
    uint32_t  seed;            /**< 复位用 PRBS 种子。 */
    uint32_t  prng;            /**< 当前 xorshift32 状态，恒非零。 */
    uint16_t  mode;            /**< 生效模式。 */
    uint16_t  ready;           /**< 初始化成功为 1。 */
} dpc_dither_f64_t;

/** @brief 初始化开关频率展频器；失败清零实例。
 *  @param[out] dither 独占实例。
 *  @param[in] cfg 标称频率、深度、边界与模式配置。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_dither_init_f64(dpc_dither_f64_t *dither, const dpc_dither_cfg_f64_t *cfg);

/** @brief 复位相位与伪随机种子至初始状态，保持配置不变。
 *  @param[in,out] dither 已初始化独占实例。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_STATE。
 */
dpc_status_t dpc_dither_reset_f64(dpc_dither_f64_t *dither);

/** @brief 推进一拍并输出有界展频后的开关频率指令。
 *  @param[in,out] dither 已初始化独占实例。
 *  @param[in] enable 1 推进并展频，0 保持标称频率不推进状态。
 *  @param[out] freq_out 输出频率 [Hz]，严格位于 [f_min, f_max]；失败清零。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_STATE / DPC_ERR_RANGE。
 *  @note 仅生成软件频率指令；无毛刺定时器重载和死区由 BSP 负责。
 */
dpc_status_t dpc_dither_run_f64(dpc_dither_f64_t *dither, uint32_t enable, dpc_f64_t *freq_out);

#ifdef __cplusplus
}
#endif
#endif
