/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_ratediv.c
 *  @brief 多速率任务分频器实现（支持错峰相位 phase，防止多慢环同拍叠加引起 ISR 峰值抖动）。
 *  @details
 *    用法示例：100 kHz 主中断中配置 3 个分频器，period=10/10/100、phase=0/5/2，
 *    可将电压外环、温度保护、状态机序控均匀错开到不同 PWM 周期执行。
 */
#include "L3/app/common/dpc_ratediv.h"
#include <stddef.h>

/** @brief 初始化多速率分频调度器并校验分频周期与错峰初始相位。
 *  @details 为不同慢环任务设置不同 phase（0 <= phase < period），可错峰调度消除 ISR 峰值叠加。
 *  @param[out] div 分频器实例指针（不可为 NULL）。
 *  @param[in]  cfg 配置结构体（period ∈ [1, DPC_RATEDIV_MAX_PERIOD]，phase < period）。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_RANGE 参数越界。
 *  @note 初始化阶段调用，失败时实例清零。
 */
dpc_status_t dpc_ratediv_init(dpc_ratediv_t *div, const dpc_ratediv_cfg_t *cfg)
{
    if (div == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_ratediv_t empty = {0};
    *div                             = empty;
    if (cfg == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((cfg->period == 0u) || (cfg->period > DPC_RATEDIV_MAX_PERIOD) || (cfg->phase >= cfg->period))
    {
        return DPC_ERR_RANGE;
    }
    div->period  = cfg->period;
    div->counter = cfg->phase;
    div->ready   = 1u;
    return DPC_OK;
}

/** @brief 重置分频计数器到指定相位并清零累计触发次数。
 *  @param[in,out] div   已初始化的分频器实例。
 *  @param[in]     phase 新的初始相位（须满足 phase < period）。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_STATE 未初始化；DPC_ERR_RANGE 相位越界。
 *  @note 适用于系统重新同步多环节拍或停机复位。
 */
dpc_status_t dpc_ratediv_reset(dpc_ratediv_t *div, uint32_t phase)
{
    if (div == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if (div->ready == 0u)
    {
        return DPC_ERR_STATE;
    }
    if (phase >= div->period)
    {
        return DPC_ERR_RANGE;
    }
    div->counter = phase;
    div->ticks   = 0u;
    return DPC_OK;
}

/** @brief 在主快环中推进一拍分频计数，判断本拍是否应执行对应慢环任务。
 *  @details O(1) 纯加减比较（无除法/取模）；计满 period 时回绕归零并返回 1。
 *  @param[in,out] div 已初始化的分频器实例。
 *  @return 1 本拍触发慢环执行；0 本拍跳过或实例未就绪。
 *  @note 快环热路径安全，单写者调用。
 */
uint32_t dpc_ratediv_step(dpc_ratediv_t *div)
{
    if ((div == NULL) || (div->ready == 0u))
    {
        return 0u;
    }
    ++div->counter;
    if (div->counter >= div->period)
    {
        div->counter = 0u;
        if (div->ticks < UINT32_MAX)
        {
            ++div->ticks;
        }
        return 1u;
    }
    return 0u;
}
