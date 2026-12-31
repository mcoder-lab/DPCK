/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file    dpc_diag_mailbox_f32.h
 * @brief   跨平台零停机内存诊断邮箱与故障前黑匣子录波控制模块（支持 XDS ERTM / SWD / J-Link RTT 后台直读）。
 *
 * @details
 *   架构机制：
 *     1. 全结构体严格采用 32 位定宽成员（uint32_t / dpc_f32_t），在 C28x（CHAR_BIT==16）与
 *        ARM/Host（CHAR_BIT==8）上均具备无歧义的固定字偏移布局；
 *     2. 采用双序号无锁发布（seq_begin / seq_end）配合 L0 内存屏障与 32 位 FNV-1a 校验和，
 *        外部调试探针或 AI 调板脚本无需暂停 CPU 即可验证并读取原子一致帧；
 *     3. 内置首次故障边沿黑匣子快照锁存（snap_*）与非侵入式外部录波命令信箱（cmd_scope），
 *        可无缝驱动 dpc_scope_f32_t 在故障发生瞬间自动强制触发保留预触发波形。
 *
 * @copyright Copyright (c) 2026 DPCK contributors
 */
#ifndef DPC_DIAG_MAILBOX_F32_H
#define DPC_DIAG_MAILBOX_F32_H

#include "L0/core/dpc_types.h"
#include "L3/app/common/dpc_scope_f32.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 固定魔数 "DPDG" (0x44504447)，供外部仿真器脚本与上位机校验符号地址。 */
#define DPC_DIAG_MAILBOX_MAGIC   UINT32_C(0x44504447)
/** 诊断邮箱内存布局版本号。 */
#define DPC_DIAG_MAILBOX_VERSION UINT32_C(1)
/** 邮箱内置实时遥测与黑匣子快照的最大浮点通道数。 */
#define DPC_DIAG_MAX_CHANNELS    8u

/** 外部调试器可在线下发的无锁录波控制命令字（CPU 消费后自动清零 cmd_scope）。 */
#define DPC_DIAG_SCOPE_CMD_NONE          0u
#define DPC_DIAG_SCOPE_CMD_ARM_IMMEDIATE 1u
#define DPC_DIAG_SCOPE_CMD_ARM_RISING    2u
#define DPC_DIAG_SCOPE_CMD_ARM_FALLING   3u
#define DPC_DIAG_SCOPE_CMD_FORCE_TRIGGER 4u
#define DPC_DIAG_SCOPE_CMD_ABORT         5u

/** 单拍慢环/后台更新输入帧。 */
typedef struct
{
    dpc_f32_t channels[DPC_DIAG_MAX_CHANNELS];      /**< 当前实时物理量通道（如母线电压、输出电压、电流、占空比）。 */
    uint32_t  channel_count;                        /**< 有效通道数，范围 [1, DPC_DIAG_MAX_CHANNELS]。 */
    uint32_t  sys_state;                            /**< 顶层系统运行状态枚举值。 */
    uint32_t  reg_mode;                             /**< 控制器当前调节模式（如 CV / CC / PFM / GFM）。 */
    uint32_t  pwm_permitted;                        /**< 功率级实际发波状态（1 发波，0 封锁）。 */
    uint32_t  hw_trip_latched;                      /**< 硬件比较器或 TripZone 锁存标志（1 触发）。 */
    uint32_t  fast_seq;                             /**< 快环 ISR / CLA 最新心跳序号。 */
    uint32_t  fast_last_cycles;                     /**< 快环最近一拍执行周期数。 */
    uint32_t  fast_wcet_cycles;                     /**< 快环历史最坏执行周期峰值（WCET）。 */
    uint32_t  active_faults;                        /**< 当前锁存的综合故障掩码。 */
} dpc_diag_mailbox_in_f32_t;

/** 零停机后台直读诊断邮箱实体（全 32 位定宽标量，可放置于专用全局 RAM 段）。 */
typedef struct
{
    uint32_t  magic;                                /**< 固定魔数 DPC_DIAG_MAILBOX_MAGIC。 */
    uint32_t  struct_version;                       /**< 结构体版本号 DPC_DIAG_MAILBOX_VERSION。 */
    uint32_t  seq_begin;                            /**< 双序号锁起点：奇数表示写入中，非零偶数表示稳定帧。 */
    uint32_t  uptime_ticks;                         /**< 邮箱累计更新节拍计数。 */
    uint32_t  channel_count;                        /**< 当前有效遥测通道数 [1, 8]。 */
    uint32_t  sys_state;                            /**< 顶层状态机当前状态。 */
    uint32_t  reg_mode;                             /**< 当前闭环调节模式。 */
    uint32_t  pwm_permitted;                        /**< 实际发波门控状态 0/1。 */
    uint32_t  hw_trip_latched;                      /**< 硬件保护跳闸实况 0/1。 */
    uint32_t  fast_seq;                             /**< 快环心跳序号。 */
    uint32_t  fast_last_cycles;                     /**< 快环最近一拍耗时周期数。 */
    uint32_t  fast_wcet_cycles;                     /**< 快环历史最坏耗时峰值周期数。 */
    dpc_f32_t channels[DPC_DIAG_MAX_CHANNELS];      /**< 实时物理量遥测镜像。 */
    uint32_t  active_faults;                        /**< 当前活跃故障位掩码。 */
    uint32_t  fault_trip_count;                     /**< 历史累计故障跳闸边沿次数。 */
    uint32_t  snap_valid;                           /**< 首次故障黑匣子快照有效标志（1 已捕获）。 */
    uint32_t  snap_fault_code;                      /**< 触发黑匣子锁存时的故障位掩码。 */
    uint32_t  snap_fault_tick;                      /**< 触发黑匣子锁存时的 uptime_ticks。 */
    uint32_t  snap_sys_state;                       /**< 触发黑匣子锁存时的系统状态。 */
    dpc_f32_t snap_channels[DPC_DIAG_MAX_CHANNELS]; /**< 故障跳闸当拍的 8 通道物理量黑匣子快照。 */
    uint32_t  scope_state;                          /**< 关联 dpc_scope_f32_t 的当前状态（无关联时为 0）。 */
    uint32_t  checksum;                             /**< 从 uptime_ticks 至 scope_state 的 32 位 FNV-1a 校验和。 */
    uint32_t  seq_end;                              /**< 双序号锁终点：稳定时等于 seq_begin。 */
    uint32_t  cmd_scope;                            /**< 外部调试器写入 DPC_DIAG_SCOPE_CMD_*，消费后自动清 0。 */
    uint32_t  cmd_trig_channel;                     /**< 外部请求的触发通道索引 [0, 3]。 */
    uint32_t  cmd_decimation;                       /**< 外部请求的录波抽取因子 [1, 65535]。 */
    dpc_f32_t cmd_trig_level;                       /**< 外部请求的录波触发电平。 */
    uint32_t  prev_faults;                          /**< 内部上一拍故障掩码，用于边沿检测。 */
    uint32_t  ready;                                /**< 初始化完成标志（1 有效）。 */
} dpc_diag_mailbox_f32_t;

/** @brief 初始化零停机诊断邮箱并复位状态（可选预武装关联录波器）。 */
dpc_status_t dpc_diag_mailbox_init_f32(dpc_diag_mailbox_f32_t *mb, uint32_t channel_count);

/** @brief 推进一拍诊断邮箱更新：处理外部录波指令、推进波形采样、锁存故障黑匣子并无锁发布遥测帧。 */
dpc_status_t dpc_diag_mailbox_step_f32(dpc_diag_mailbox_f32_t *mb, const dpc_diag_mailbox_in_f32_t *in,
                                       dpc_scope_f32_t *scope);

/** @brief 清除已锁存的首次故障黑匣子快照（不影响累计跳闸计数 fault_trip_count）。 */
dpc_status_t dpc_diag_mailbox_clear_fault_snap_f32(dpc_diag_mailbox_f32_t *mb);

/** @brief 校验拷贝出的诊断邮箱副本是否满足魔数、版本、双序号一致且 FNV-1a 校验和完整。 */
dpc_status_t dpc_diag_mailbox_verify_snapshot_f32(const dpc_diag_mailbox_f32_t *snapshot);

#ifdef __cplusplus
}
#endif

#endif /* DPC_DIAG_MAILBOX_F32_H */
