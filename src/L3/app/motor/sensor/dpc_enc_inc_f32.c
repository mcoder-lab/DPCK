/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_enc_inc_f32.c
 *  @brief 计数器回绕下的增量编码器电角度和机械测速实现。
 *  @details
 *    1. 电角度解算采用浮点倒数估商 + 整数乘积误差校正，快环热路径零整除指令；
 *    2. 入口对空指针、未初始化及 count >= counts_per_rev 越界计数均做防卫，杜绝无符号下溢；
 *    3. 测速基于有符号半圈展开，自动处理计数器 0 <-> (counts_per_rev - 1) 双向回绕。
 */
#include "L3/app/motor/sensor/dpc_enc_inc_f32.h"
#include "L0/core/dpc_finite.h"
#include "L1/math/dpc_angle_f32.h"
#include <stddef.h>

/** @brief 初始化增量编码器电角度解算与 M 法测速实例。
 *  @details 预计算单圈倒数 rev_per_count 与测速比例系数 speed_factor，消除快/慢环除法；失败清零。
 *  @param[out] enc      编码器实例指针（不可为 NULL）。
 *  @param[in]  cfg      编码器硬件参数（每圈计数 <=2^20、零位偏置、极对数与方向 ±1）。
 *  @param[in]  ts_speed 慢环测速调用周期 [s]，范围 [1e-6, 1.0]。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针或非有限值；DPC_ERR_RANGE 参数越界。
 *  @note 初始化阶段调用。
 */
dpc_status_t dpc_enc_inc_init_f32(dpc_enc_inc_f32_t *enc, const dpc_enc_inc_cfg_f32_t *cfg, dpc_f32_t ts_speed)
{
    if (enc == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_enc_inc_f32_t empty = {0};
    *enc                          = empty;
    if ((cfg == NULL) || !dpc_isfinite_f32(ts_speed))
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->counts_per_rev < 2u) || (cfg->counts_per_rev > 1048576u) || (cfg->zero >= cfg->counts_per_rev) ||
        (cfg->pole_pairs == 0u) || (cfg->pole_pairs > 128u) || ((cfg->direction != 1) && (cfg->direction != -1)) ||
        (ts_speed < 1.0e-6f) || (ts_speed > 1.0f))
    {
        return DPC_ERR_RANGE;
    }
    enc->cfg = *cfg;
    /* 经上界 2^20 校验，单圈计数可由 IEEE-754 f32 精确无损表示。 */
    enc->rev_per_count = 1.0f / (dpc_f32_t)cfg->counts_per_rev;
    enc->speed_factor  = (DPC_M_TWO_PI_F32 * enc->rev_per_count) / ts_speed;
    enc->ready         = 1u;
    return DPC_OK;
}

/** @brief 复位编码器测速历史基准，下次调用 dpc_enc_inc_run_f32() 将以新计数重新建基。
 *  @param[in,out] enc 已初始化的编码器实例。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_STATE 未初始化。
 *  @note 适用于停机重启或硬件编码器计数器被清零后避免测速跳变。
 */
dpc_status_t dpc_enc_inc_reset_f32(dpc_enc_inc_f32_t *enc)
{
    if (enc == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if (enc->ready == 0u)
    {
        return DPC_ERR_STATE;
    }
    enc->previous = 0u;
    enc->valid    = 0u;
    return DPC_OK;
}

/** @brief 根据编码器当前原始计数值无整除解算转子电角度 [0, 2π)。
 *  @details 先扣除零位偏置并乘极对数，再用浮点倒数估商 + 整数误差校正求余，并按 direction 调整转向。
 *  @param[in] enc   已初始化的编码器实例（只读）。
 *  @param[in] count 当前硬件 QEP/TIM 计数值（若越界 >= counts_per_rev 自动取模防下溢）。
 *  @return 转子电角度 [rad]，范围 [0, 2π)；实例空或未初始化返回 0。
 *  @note 快环纯只读可重入调用。
 */
dpc_f32_t dpc_enc_inc_angle_f32(const dpc_enc_inc_f32_t *enc, uint32_t count)
{
    if ((enc == NULL) || (enc->ready == 0u))
    {
        return 0.0f;
    }
    const uint32_t period = enc->cfg.counts_per_rev;
    /* 防御外部硬件毛刺或直接调用传入 count >= period，杜绝后续无符号减法下溢。 */
    if (count >= period)
    {
        count %= period;
    }
    const uint32_t offset = enc->cfg.zero;
    const uint32_t ticks  = (count >= offset) ? (count - offset) : (period - (offset - count));

    /* 乘积 scaled <= 2^27、商 revolutions <= 128。
     * 先用浮点倒数估算整数圈数，再以整数乘积双向微调，快环零整除开销得到精确电角度余数。
     */
    const uint32_t scaled      = ticks * enc->cfg.pole_pairs;
    const uint32_t revolutions = (uint32_t)((dpc_f32_t)scaled * enc->rev_per_count);
    uint32_t       base        = revolutions * period;
    if (base > scaled)
    {
        base -= period;
    }
    uint32_t electrical = scaled - base;
    if (electrical >= period)
    {
        electrical -= period;
    }
    if ((enc->cfg.direction < 0) && (electrical != 0u))
    {
        electrical = period - electrical;
    }
    return DPC_M_TWO_PI_F32 * ((dpc_f32_t)electrical * enc->rev_per_count);
}

/** @brief 执行单拍 M 法差分测速并自动处理计数器零点双向回绕。
 *  @details 首帧仅建立基准计数返回 0；后续帧按 ±counts_per_rev/2 半圈展开差分并换算机械角速度。
 *  @param[in,out] enc   已初始化的编码器实例。
 *  @param[in]     count 当前编码器计数值（越界自动取模保护）。
 *  @return 机械角速度 [rad/s]（带方向符号）；未初始化或首帧返回 0。
 *  @note 按初始化时指定的 ts_speed 固定周期调用。
 */
dpc_f32_t dpc_enc_inc_run_f32(dpc_enc_inc_f32_t *enc, uint32_t count)
{
    if ((enc == NULL) || (enc->ready == 0u))
    {
        return 0.0f;
    }
    const uint32_t uperiod = enc->cfg.counts_per_rev;
    if (count >= uperiod)
    {
        count %= uperiod;
    }
    if (enc->valid == 0u)
    {
        /* 首帧仅建立基准计数，避免未知初始位置引起测速尖峰。 */
        enc->previous = count;
        enc->valid    = 1u;
        return 0.0f;
    }
    /* 计数上界 2^20，有符号转换与半圈展开差值均严格落在 int32_t 安全范围内。 */
    int32_t       delta  = (int32_t)count - (int32_t)enc->previous;
    const int32_t period = (int32_t)uperiod;
    enc->previous        = count;
    if (delta > (period / 2))
    {
        delta -= period;
    }
    else if (delta < -(period / 2))
    {
        delta += period;
    }
    else
    {
        /* 未跨越计数器零点。 */
    }
    return (dpc_f32_t)(delta * enc->cfg.direction) * enc->speed_factor;
}
