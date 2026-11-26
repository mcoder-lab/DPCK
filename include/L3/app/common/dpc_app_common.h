/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_app_common.h
 *  @brief L3 应用层统一生命周期状态机与标准故障位契约。
 *  @details 为数字电源与电机控制应用提供一致的状态枚举、标准故障掩码、
 *           确定性状态迁移与安全复归逻辑，便于上位机遥测与多拓扑统一管理。
 */
#ifndef DPC_APP_COMMON_H
#define DPC_APP_COMMON_H

#include "L0/core/dpc_assert.h"
#include "L0/core/dpc_types.h"
#include "L2/pe/protect/dpc_fault.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/** L3 标准应用生命周期状态。 */
#define DPC_APP_STATE_IDLE 0u      /**< 待机/未使能，封锁 PWM。 */
#define DPC_APP_STATE_INIT 1u      /**< 初始化/预充电/预对齐阶段。 */
#define DPC_APP_STATE_SOFTSTART 2u /**< 软启动/爬坡过渡阶段。 */
#define DPC_APP_STATE_RUN 3u       /**< 正常闭环运行阶段。 */
#define DPC_APP_STATE_STOPPING 4u  /**< 受控停机退磁/卸荷阶段。 */
#define DPC_APP_STATE_FAULT 5u     /**< 故障锁存，立即封锁 PWM。 */

/** L3 标准跨拓扑故障位掩码（低 7 位直接对齐 L2 DPC_FAULT_*，高位按拓扑语义扩展）。 */
#define DPC_APP_FAULT_NONE UINT32_C(0)
#define DPC_APP_FAULT_INPUT DPC_FAULT_INPUT             /**< 输入异常（欠压/过压/参数非法）。 */
#define DPC_APP_FAULT_BUS DPC_FAULT_BUS                 /**< 直流母线欠压/过压异常。 */
#define DPC_APP_FAULT_OVERCURRENT DPC_FAULT_OVERCURRENT /**< 过流（相电流/电感电流）。 */
#define DPC_APP_FAULT_OVERVOLTAGE DPC_FAULT_OVERVOLTAGE /**< 输出/母线过压。 */
#define DPC_APP_FAULT_SENSOR DPC_FAULT_ENCODER          /**< 编码器/霍尔/采样传感器故障。 */
#define DPC_APP_FAULT_NUMERIC DPC_FAULT_NUMERIC         /**< 数值非有限（NaN/Inf）。 */
#define DPC_APP_FAULT_ESTIMATOR DPC_FAULT_ESTIMATOR     /**< 观测器/锁相环失锁。 */
#define DPC_APP_FAULT_OT DPC_FAULT_OVERTEMP             /**< 过温（功率管/绕组）。 */
#define DPC_APP_FAULT_OVERSPEED DPC_FAULT_OVERSPEED     /**< 电机超速/飞车。 */
#define DPC_APP_FAULT_GRID_SYNC DPC_FAULT_GRID_SYNC     /**< 电网频率/相序/LVRT 同步异常。 */
#define DPC_APP_FAULT_HW_TRIP DPC_FAULT_HW_TRIP         /**< 硬件比较器/TripZone 封波。 */

/** L3 标准生命周期管理实例。 */
typedef struct
{
    dpc_fault_t fault;          /**< 标准故障锁存器。 */
    uint16_t    state;          /**< 当前 DPC_APP_STATE_*。 */
    uint16_t    ready;          /**< 初始化成功标记。 */
    uint32_t    ticks_in_state; /**< 当前状态驻留拍数（饱和计数）。 */
} dpc_app_lifecycle_t;

/** L3 标准生命周期每拍输入。 */
typedef struct
{
    uint16_t enable;            /**< 1 请求使能，0 请求停机。 */
    uint16_t init_done;         /**< 1 表示预充/预对齐完成。 */
    uint16_t softstart_done;    /**< 1 表示软启动/爬坡完成。 */
    uint16_t stop_done;         /**< 1 表示受控停机完成。 */
    uint16_t clear_fault;       /**< 1 请求清故障（仅在 enable==0 且当前无活跃故障时生效）。 */
    uint32_t active_faults;     /**< 当前拍活跃 DPC_APP_FAULT_* 位图。 */
} dpc_app_lifecycle_in_t;

/** @brief 初始化 L3 标准生命周期实例为 IDLE 态。
 *  @param[out] lc 实例指针。
 *  @return DPC_OK / DPC_ERR_PARAM。
 */
dpc_status_t dpc_app_lifecycle_init(dpc_app_lifecycle_t *lc);

/** @brief 执行一拍标准生命周期与故障联锁迁移。
 *  @param[in,out] lc 已初始化实例。
 *  @param[in] in 使能、阶段完成与活跃故障输入。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_STATE。
 */
dpc_status_t dpc_app_lifecycle_step(dpc_app_lifecycle_t *lc, const dpc_app_lifecycle_in_t *in);

/** @brief 返回标准状态的可读 ASCII 名称。
 *  @param[in] state DPC_APP_STATE_* 枚举值。
 *  @return 常量静态字符串指针。
 */
const char *dpc_app_state_name(uint16_t state);

/** @brief 判断当前是否处于允许发波的状态（仅 SOFTSTART / RUN / STOPPING 白名单，严禁 INIT 预充期发波）。 */
DPC_FORCE_INLINE uint16_t dpc_app_pwm_permitted(const dpc_app_lifecycle_t *lc)
{
    DPC_ASSERT(lc != NULL);
    return (uint16_t)((lc->ready != 0u) && (lc->fault.active == 0u) &&
                      ((lc->state == DPC_APP_STATE_SOFTSTART) || (lc->state == DPC_APP_STATE_RUN) ||
                       (lc->state == DPC_APP_STATE_STOPPING)));
}

/** @brief 判断当前是否处于正常闭环运行态。 */
DPC_FORCE_INLINE uint16_t dpc_app_is_running(const dpc_app_lifecycle_t *lc)
{
    DPC_ASSERT(lc != NULL);
    return (uint16_t)((lc->ready != 0u) && (lc->state == DPC_APP_STATE_RUN));
}

/** @brief 判断当前是否处于故障锁存态。 */
DPC_FORCE_INLINE uint16_t dpc_app_is_faulted(const dpc_app_lifecycle_t *lc)
{
    DPC_ASSERT(lc != NULL);
    return (uint16_t)((lc->state == DPC_APP_STATE_FAULT) || (lc->fault.active != 0u));
}

#ifdef __cplusplus
}
#endif
#endif
