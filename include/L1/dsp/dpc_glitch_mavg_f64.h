/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_glitch_mavg_f32.h。 */
/**
 * @file    dpc_glitch_mavg_f64.h
 * @brief   双精度三点中值抗毛刺与定长无漂移均值复合滤波器（仅 CPU 双精度执行）。
 *
 * @details
 *   离散结构：
 *     1. 前端三点中值限幅：用最近两拍原始样本 x[n-1]、x[n-2] 夹逼当前样本 x[n]，
 *        单拍剔除功率开关换流耦合的单脉冲尖峰毛刺；
 *     2. 后端定长直接求和均值：对环形窗口 w[0..N-1] 直接展开求和并乘预计算倒数 1/N，
 *        彻底消除递推滑窗累加器在高频长时运行下的浮点舍入漂移。
 *
 *   适用场景：高频开关电源远端输出电压、母线电压与电流反馈环路去毛刺平滑。
 *
 * @copyright Copyright (c) 2026 DPCK contributors
 */
#ifndef DPC_GLITCH_MAVG_F64_H
#define DPC_GLITCH_MAVG_F64_H

#include "L0/core/dpc_assert.h"
#include "L1/math/dpc_basic_f64.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 允许配置的最大均值窗口长度。 */
#define DPC_GLITCH_MAVG_MAX_LEN 32u

/** 抗毛刺无漂移均值滤波器实例（全 32 位定宽成员，CPU 与 CLA 布局一致）。 */
typedef struct
{
    dpc_f64_t window[DPC_GLITCH_MAVG_MAX_LEN]; /**< 中值剔除后的环形样本窗口。 */
    dpc_f64_t inv_length;                      /**< 预计算窗口长度倒数 1/N [-]。 */
    dpc_f64_t prev;                            /**< 上一拍原始输入样本 x[n-1]。 */
    dpc_f64_t older;                           /**< 上两拍原始输入样本 x[n-2]。 */
    uint32_t  length;                          /**< 有效窗口长度 N，范围 [1, 32]。 */
    uint32_t  next;                            /**< 下一次写入的环形缓冲索引 [0, N-1]。 */
    uint32_t  primed;                          /**< 首拍种子自动填充完成标志（1 已填充）。 */
    uint32_t  ready;                           /**< 初始化完成标志（1 有效）。 */
} dpc_glitch_mavg_f64_t;

#if !DPC_TARGET_CLA
/**
 * @brief 初始化抗毛刺无漂移均值滤波器并预计算窗口倒数 1/N。
 * @param[out] filter 滤波器实例指针（不可为 NULL）。
 * @param[in]  length 均值窗口长度 N，范围 [1, DPC_GLITCH_MAVG_MAX_LEN]。
 * @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_RANGE 窗口长度越界。
 * @note 初始化阶段调用；首拍有效输入到来时将自动以首样本无阶跃播种整个窗口。
 */
dpc_status_t dpc_glitch_mavg_init_f64(dpc_glitch_mavg_f64_t *filter, uint32_t length);

/**
 * @brief 复位滤波器历史状态；若给出有限初值则立即预填充窗口，否则待下一拍自动播种。
 * @param[in,out] filter  已初始化的滤波器实例。
 * @param[in]     initial 预填充初值，输入应当有限。
 * @param[in]     seed_now 非 0 时立即用 initial 填满窗口；为 0 时退回待首样本自动播种状态。
 * @return DPC_OK 成功；DPC_ERR_PARAM 空指针或非有限初值；DPC_ERR_STATE 实例未初始化。
 */
dpc_status_t dpc_glitch_mavg_reset_f64(dpc_glitch_mavg_f64_t *filter, dpc_f64_t initial, uint32_t seed_now);

/**
 * @brief CPU 带契约校验的单拍滤波入口。
 * @param[in,out] filter 已初始化的滤波器实例。
 * @param[in]     sample 当前原始采样值（必须为有限浮点数）。
 * @param[out]    out    滤波后输出指针（不可为 NULL）。
 * @return DPC_OK 成功；DPC_ERR_PARAM 空指针或非有限输入；DPC_ERR_STATE 未初始化。
 */
dpc_status_t dpc_glitch_mavg_run_f64(dpc_glitch_mavg_f64_t *filter, dpc_f64_t sample, dpc_f64_t *out);
#endif

/**
 * @brief 快速内联单拍抗毛刺均值更新（支持 CPU 快环 ISR 与 CLA）。
 * @param[in,out] filter 已完成初始化（或由 CLA 静态装载 length 与 inv_length）的有效实例。
 * @param[in]     sample 有限原始输入样本。
 * @return 三点中值剔除单点毛刺后的 N 点算术平均值。
 * @note MISRA 偏离 DEV-01：高频快环省略空指针与非有限分支，由调用方保障输入有限性。
 */
DPC_FORCE_INLINE dpc_f64_t dpc_glitch_mavg_step_inline_f64(dpc_glitch_mavg_f64_t *filter, dpc_f64_t sample)
{
    DPC_ASSERT(filter != NULL);
    DPC_ASSERT((filter->length >= 1u) && (filter->length <= DPC_GLITCH_MAVG_MAX_LEN));

    const uint16_t len = (uint16_t)filter->length;
    if (filter->primed == 0u)
    {
        filter->prev  = sample;
        filter->older = sample;
        for (uint16_t i = 0u; i < len; ++i)
        {
            filter->window[i] = sample;
        }
        filter->next   = 0u;
        filter->primed = 1u;
        return sample;
    }

    const dpc_f64_t low           = dpc_min_f64(filter->prev, filter->older);
    const dpc_f64_t high          = dpc_max_f64(filter->prev, filter->older);
    const dpc_f64_t despiked      = dpc_max_f64(low, dpc_min_f64(high, sample));
    filter->window[filter->next]  = despiked;
    filter->older                 = filter->prev;
    filter->prev                  = sample;
    ++filter->next;
    if ((uint16_t)filter->next >= len)
    {
        filter->next = 0u;
    }

    dpc_f64_t sum = 0.0;
    for (uint16_t i = 0u; i < len; ++i)
    {
        sum += filter->window[i];
    }
    return sum * filter->inv_length;
}

#ifdef __cplusplus
}
#endif

#endif /* DPC_GLITCH_MAVG_F64_H */
