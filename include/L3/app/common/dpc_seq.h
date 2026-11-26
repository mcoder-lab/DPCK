/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_seq.h
 *  @brief 通用电源生命周期时序框架（初始化→自检→预充电→软启动→运行→停机→故障→受限恢复）。
 */
#ifndef DPC_SEQ_H
#define DPC_SEQ_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 电源时序标准状态枚举值（定宽存储，不用 C enum 进结构体）。 */
#define DPC_SEQ_INIT 0u
#define DPC_SEQ_SELF_TEST 1u
#define DPC_SEQ_PRECHARGE 2u
#define DPC_SEQ_SOFTSTART 3u
#define DPC_SEQ_RUN 4u
#define DPC_SEQ_STOP 5u
#define DPC_SEQ_FAULT 6u
#define DPC_SEQ_RECOVERY 7u

/** 电源时序节拍与重试预算配置（所有时间均以调用拍数计）。 */
typedef struct
{
    uint32_t self_test_ticks;   /**< 自检最小停留拍数，范围 [1, 1000000]。 */
    uint32_t precharge_timeout; /**< 预充电超时拍数，范围 [1, 1000000]。 */
    uint32_t softstart_timeout; /**< 软启动超时拍数，范围 [1, 1000000]。 */
    uint32_t stop_ticks;        /**< 停机安全泄放拍数，范围 [1, 1000000]。 */
    uint32_t recovery_delay;    /**< 故障自动恢复前冷静拍数，范围 [1, 1000000]。 */
    uint16_t max_retries;       /**< 最大自动恢复次数，范围 [0, 100]；0 表示禁止自动重试。 */
    uint16_t reserved;          /**< 保留对齐字段，应置 0。 */
} dpc_seq_cfg_t;

/** 单拍外部条件输入。 */
typedef struct
{
    uint16_t enable_cmd;        /**< 上层运行使能命令 0 或 1。 */
    uint16_t self_test_ok;      /**< 自检通过 1，未通过 0。 */
    uint16_t precharge_ok;      /**< 母线预充电完成 1，未完成 0。 */
    uint16_t softstart_done;    /**< 软启动到达目标 1，未到达 0。 */
    uint16_t fault_active;      /**< 存在硬件或软件活动故障 1，无故障 0。 */
    uint16_t fault_recoverable; /**< 当前故障允许受限自动重试为 1，不可恢复为 0。 */
    uint16_t clear_fault_cmd;   /**< 停机确认后人工清故障命令 0 或 1。 */
    uint16_t reserved;          /**< 保留对齐字段，应置 0。 */
} dpc_seq_in_t;

/** 单拍时序许可输出（由 BSP/上层执行，本模块不直接操作硬件）。 */
typedef struct
{
    uint16_t state;             /**< 当前生命周期状态 DPC_SEQ_*。 */
    uint16_t precharge_en;      /**< 预充继电器/回路许可 0 或 1。 */
    uint16_t pwm_en;            /**< 功率级 PWM 使能许可 0 或 1。 */
    uint16_t softstart_en;      /**< 软启动斜坡使能许可 0 或 1。 */
    uint16_t fault_latched;     /**< 处于故障锁存或恢复冷却态为 1。 */
    uint16_t timeout_fault;     /**< 因预充/软启超时触发故障为 1。 */
    uint16_t retries_used;      /**< 已消耗的自动恢复次数。 */
    uint16_t reserved;          /**< 保留对齐字段，固定 0。 */
} dpc_seq_out_t;

/** 时序控制器实例（单一写者）。 */
typedef struct
{
    dpc_seq_cfg_t cfg;          /**< 只读时序配置副本。 */
    uint32_t      state_ticks;  /**< 当前状态已停留拍数。 */
    uint16_t      state;        /**< 当前状态。 */
    uint16_t      retries_used; /**< 已消耗重试次数。 */
    uint16_t      timeout_flag; /**< 最近一次超时故障标记。 */
    uint16_t      ready;        /**< 初始化成功为 1。 */
    uint16_t      disarm_req;   /**< 停机后需见 enable_cmd==0 才可再启。 */
    uint16_t      reserved;     /**< 32 位对齐保留字段，固定 0。 */
} dpc_seq_t;

/** @brief 初始化通用电源时序框架；失败清零实例。
 *  @param[out] seq 独占实例。
 *  @param[in] cfg 拍数超时与重试次数配置。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_seq_init(dpc_seq_t *seq, const dpc_seq_cfg_t *cfg);

/** @brief 复位时序器回到 INIT 安全关闭态并清零重试计数。
 *  @param[in,out] seq 已初始化独占实例。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_STATE。
 */
dpc_status_t dpc_seq_reset(dpc_seq_t *seq);

/** @brief 推进一拍电源生命周期状态机并生成软件使能许可。
 *  @param[in,out] seq 已初始化独占实例。
 *  @param[in] in 本拍使能、预充/软启状态与故障输入。
 *  @param[out] out 本拍输出许可，失败时全清零（安全关断）。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_STATE。
 *  @note 任意状态遇 fault_active=1 立即进 FAULT 并撤回全部使能许可。
 */
dpc_status_t dpc_seq_step(dpc_seq_t *seq, const dpc_seq_in_t *in, dpc_seq_out_t *out);

#ifdef __cplusplus
}
#endif
#endif
