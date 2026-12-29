/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_fault.h
 *  @brief 单写者的锁存故障字。
 */
#ifndef DPC_FAULT_H
#define DPC_FAULT_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DPC_FAULT_INPUT UINT32_C(0x01)
#define DPC_FAULT_BUS UINT32_C(0x02)
#define DPC_FAULT_OVERCURRENT UINT32_C(0x04)
#define DPC_FAULT_OVERVOLTAGE UINT32_C(0x08)
#define DPC_FAULT_ENCODER UINT32_C(0x10)
#define DPC_FAULT_NUMERIC UINT32_C(0x20)
#define DPC_FAULT_ESTIMATOR UINT32_C(0x40)
#define DPC_FAULT_OVERTEMP UINT32_C(0x80)
#define DPC_FAULT_OVERSPEED UINT32_C(0x100)
#define DPC_FAULT_GRID_SYNC UINT32_C(0x200)
#define DPC_FAULT_HW_TRIP UINT32_C(0x400)

/** 锁存故障。调用方负责串行化访问。 */
typedef struct
{
    uint32_t active;         /**< 已锁存的位掩码。 */
} dpc_fault_t;

/** @brief 锁存指定位。
 *  @param[in,out] fault 有效故障实例。
 *  @param[in] mask 待设置位，允许为零。
 *  @note 任意上下文，常数时间。实例只允许一个写者。
 */
void dpc_fault_set(dpc_fault_t *fault, uint32_t mask);

/** @brief 清除指定位。
 *  @param[in,out] fault 有效故障实例。
 *  @param[in] mask 待清除位，允许为零。
 *  @note 应用确认停机和恢复条件后调用。
 */
void dpc_fault_clear(dpc_fault_t *fault, uint32_t mask);


/** @brief 故障分级与恢复策略实例，独立于既有 dpc_fault_t 的 ABI。 */
typedef struct
{
    dpc_fault_t bits;        /**< 实际锁存故障。 */
    uint32_t    recoverable; /**< 可恢复的位掩码；永久故障不可自动复位。 */
    uint16_t    retry_limit; /**< 自动重试总额度 [0,1000]。 */
    uint16_t    retries;     /**< 已经执行重试的总次数。 */
} dpc_fault_policy_t;

/** @brief 初始化恢复策略，失败清零。
 *  @param[out] policy 独占状态。
 *  @param[in] recoverable 软件允许重试的故障掩码。
 *  @param[in] retry_limit 自动重试额度 [0,1000]。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_fault_policy_init(dpc_fault_policy_t *policy,
                                    uint32_t recoverable, uint16_t retry_limit);

/** @brief 直接锁存软件故障，不延迟硬件危险判定。
 *  @param[in,out] policy 有效状态。
 *  @param[in] mask 指定位，可为零。
 */
void dpc_fault_policy_set(dpc_fault_policy_t *policy, uint32_t mask);

/** @brief 返回最高优先级单故障位。
 *  @param[in] policy 有效实例。
 *  @return 高到低：过流、过压、数值、母线、编码器、观测器、输入；
 *          其它未知故障优先级最低，按最低非零位返回；零故障返回零。
 *  @note 常数时间，未赋予风险等级的位不会被忽略。
 */
uint32_t dpc_fault_policy_primary(const dpc_fault_policy_t *policy);

/** @brief 恢复资格仅检查可恢复掩码与剩余额度。
 *  @param[in] policy 有效状态。
 *  @return 1 符合本层软件恢复资格，0 不符合。
 *  @note 实际复位/重启必须由 L3 完成硬件复位和停机仲裁。
 */
uint16_t dpc_fault_policy_can_retry(const dpc_fault_policy_t *policy);

/** @brief 应用确认源故障已清除后执行一次软件重试，计数后清锁存。
 *  @param[in,out] policy 有效实例。
 *  @return DPC_OK 或 DPC_ERR_STATE，额度耗尽/不可恢复故障不清位。
 */
dpc_status_t dpc_fault_policy_retry(dpc_fault_policy_t *policy);

/** @brief 只能在外部已确认停机后人工完全清零计数及故障锁存。
 *  @param[in,out] policy 有效实例。
 */
void dpc_fault_policy_manual_reset(dpc_fault_policy_t *policy);

#ifdef __cplusplus
}
#endif
#endif
