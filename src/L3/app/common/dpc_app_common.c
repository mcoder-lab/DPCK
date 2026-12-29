/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_app_common.c
 *  @brief L3 应用层统一生命周期状态机与故障复归实现。
 *  @details
 *    状态流转：IDLE -> INIT(预充/校准,禁发PWM) -> SOFTSTART -> RUN -> STOPPING -> IDLE。
 *    任意状态只要检测到活跃故障即锁存进入 FAULT 并封波；仅在 FAULT 态且
 *    enable==0、clear_fault==1、当前无活跃故障时才允许清除故障回到 IDLE。
 */
#include "L3/app/common/dpc_app_common.h"

/** @brief 初始化 L3 统一生命周期状态机实例。
 *  @details 将实例清零后置入 IDLE 空闲态（禁止发波）并标记 ready=1，保证启动前绝不残留历史故障。
 *  @param[out] lc 生命周期实例指针（不可为 NULL）。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针。
 *  @note 初始化阶段调用，非中断热路径。
 */
dpc_status_t dpc_app_lifecycle_init(dpc_app_lifecycle_t *lc)
{
    if (lc == NULL)
    {
        return DPC_ERR_PARAM;
    }
    const dpc_app_lifecycle_t empty = {0};
    *lc                             = empty;
    lc->state                       = DPC_APP_STATE_IDLE;
    lc->ready                       = 1u;
    return DPC_OK;
}

/** @brief 推进一拍统一生命周期状态机并执行故障锁存与安全复归仲裁。
 *  @details
 *    阶段 1：按位或锁存本拍活跃故障，任何非零故障强制拉入 FAULT 封波；
 *    阶段 2：处于 FAULT 时，仅当 enable==0、clear_fault!=0 且当前无活跃故障源才允许清故障回 IDLE；
 *    阶段 3：无故障时按 IDLE -> INIT(预充禁发波) -> SOFTSTART -> RUN -> STOPPING -> IDLE 流转；
 *    阶段 4：切态清零驻留计数 ticks_in_state，同态饱和自增供上层超时监控。
 *  @param[in,out] lc 已初始化的生命周期实例。
 *  @param[in]     in 本拍使能、阶段完成标志、清故障请求与活跃故障掩码。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_STATE 未初始化。
 *  @note 建议在固定周期慢环/序控节拍（如 1 kHz）调用，单写者访问。
 */
dpc_status_t dpc_app_lifecycle_step(dpc_app_lifecycle_t *lc, const dpc_app_lifecycle_in_t *in)
{
    if ((lc == NULL) || (in == NULL))
    {
        return DPC_ERR_PARAM;
    }
    if (lc->ready == 0u)
    {
        return DPC_ERR_STATE;
    }

    const uint16_t prev_state = lc->state;
    /* 本拍所有活跃故障位按位或锁存，确保瞬态过流/硬件封波不被后续清零掩盖。 */
    dpc_fault_set(&lc->fault, in->active_faults);

    if (lc->fault.active != 0u)
    {
        /* 仅当已处于 FAULT、运行使能撤除、故障源已消失且显式请求清故障时才允许复归 IDLE。 */
        if ((lc->state == DPC_APP_STATE_FAULT) && (in->enable == 0u) && (in->clear_fault != 0u) &&
            (in->active_faults == 0u))
        {
            dpc_fault_clear(&lc->fault, lc->fault.active);
            if (lc->fault.active == 0u)
            {
                lc->state = DPC_APP_STATE_IDLE;
            }
        }
        else
        {
            lc->state = DPC_APP_STATE_FAULT;
        }
    }
    else
    {
        switch (lc->state)
        {
            case DPC_APP_STATE_IDLE:
                /* 收到使能后先进入 INIT（预充/零偏校准，禁止发 PWM）；若已就绪可直接进软启。 */
                if (in->enable != 0u)
                {
                    lc->state = (in->init_done != 0u) ? DPC_APP_STATE_SOFTSTART : DPC_APP_STATE_INIT;
                }
                break;

            case DPC_APP_STATE_INIT:
                if (in->enable == 0u)
                {
                    lc->state = DPC_APP_STATE_IDLE;
                }
                else if (in->init_done != 0u)
                {
                    lc->state = DPC_APP_STATE_SOFTSTART;
                }
                break;

            case DPC_APP_STATE_SOFTSTART:
                if (in->enable == 0u)
                {
                    lc->state = (in->stop_done != 0u) ? DPC_APP_STATE_IDLE : DPC_APP_STATE_STOPPING;
                }
                else if (in->softstart_done != 0u)
                {
                    lc->state = DPC_APP_STATE_RUN;
                }
                break;

            case DPC_APP_STATE_RUN:
                if (in->enable == 0u)
                {
                    lc->state = (in->stop_done != 0u) ? DPC_APP_STATE_IDLE : DPC_APP_STATE_STOPPING;
                }
                break;

            case DPC_APP_STATE_STOPPING:
                /* 受控停机阶段维持停机退磁/卸荷，直到 stop_done==1 后返回 IDLE。 */
                if (in->stop_done != 0u)
                {
                    lc->state = DPC_APP_STATE_IDLE;
                }
                break;

            default:
                /* 防御内存翻转导致的非法状态值：强制落入 FAULT 封锁 PWM。 */
                lc->state = DPC_APP_STATE_FAULT;
                break;
        }
    }

    /* 状态切换时清零驻留计数器；同态停留采用饱和自增，避免 32 位回绕。 */
    if (lc->state != prev_state)
    {
        lc->ticks_in_state = 0u;
    }
    else if (lc->ticks_in_state < 0xFFFFFFFFuL)
    {
        ++lc->ticks_in_state;
    }
    return DPC_OK;
}

/** @brief 将生命周期状态枚举值映射为静态只读英文名称字符串。
 *  @param[in] state 生命周期状态码（DPC_APP_STATE_*）。
 *  @return 只读常量字符串（如 "IDLE"、"RUN"、"FAULT"，非法值返回 "UNKNOWN"）。
 *  @note 纯只读可重入函数，供串口日志与上位机遥测显示。
 */
const char *dpc_app_state_name(uint16_t state)
{
    switch (state)
    {
        case DPC_APP_STATE_IDLE:
            return "IDLE";
        case DPC_APP_STATE_INIT:
            return "INIT";
        case DPC_APP_STATE_SOFTSTART:
            return "SOFTSTART";
        case DPC_APP_STATE_RUN:
            return "RUN";
        case DPC_APP_STATE_STOPPING:
            return "STOPPING";
        case DPC_APP_STATE_FAULT:
            return "FAULT";
        default:
            return "UNKNOWN";
    }
}
