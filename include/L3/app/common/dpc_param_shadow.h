/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_param_shadow.h
 *  @brief 跨上下文（后台单写者、快环 ISR 单读者）无锁双缓冲参数影子更新。
 *  @details 以 32 位定宽字为单位拷贝，兼容 C99、C28x 16 位寻址及 Cortex-A9/M 内存模型。
 *           严格并发契约（SPSC）：
 *           1) 仅允许唯一后台写者串行调用 publish，禁止多个任务/线程并发发布；
 *           2) 仅允许唯一快环读者调用 consume/active；
 *           3) 仅适用于同核主循环与中断上下文（或已由外部关闭/维护 Cache 一致性的单写单读共享区），
 *              不作为 SMP 多核通用原子互斥原语。
 */
#ifndef DPC_PARAM_SHADOW_H
#define DPC_PARAM_SHADOW_H

#include "L0/core/dpc_barrier.h"
#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 单块影子参数允许的最大 32 位字数（64 字 = 256 字节 / 128 个 C28x 字）。 */
#define DPC_PARAM_SHADOW_MAX_WORDS 64u

/** 双缓冲参数影子实例。 */
typedef struct
{
    uint32_t          buffers[2][DPC_PARAM_SHADOW_MAX_WORDS]; /**< 活动与影子双缓冲区。 */
    uint32_t          word_count;                             /**< 有效 32 位字数 [1, 64]。 */
    volatile uint32_t active_idx;                             /**< 当前活动槽索引 0 或 1。 */
    volatile uint32_t pending;                                /**< 后台发布待消费标志 0 或 1。 */
    uint32_t          generation;                             /**< 快环已提交参数版本号。 */
    uint32_t          ready;                                  /**< 初始化成功为 1。 */
} dpc_param_shadow_t;

/** @brief 初始化参数影子，并装入初始参数字块；失败清零。
 *  @param[out] shadow 实例，须在快环启动前完成初始化。
 *  @param[in] initial_words 初始参数数组，长度不少于 word_count。
 *  @param[in] word_count 参数块 32 位字数，范围 [1, DPC_PARAM_SHADOW_MAX_WORDS]。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_param_shadow_init(dpc_param_shadow_t *shadow, const uint32_t *initial_words, uint32_t word_count);

/** @brief 后台发布新参数至非活动影子槽，经内存屏障后置待更新标志。
 *  @param[in,out] shadow 已初始化实例（仅后台写者调用）。
 *  @param[in] new_words 新参数数组，长度不少于 word_count。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_STATE（未初始化或上一批尚未被快环消费）。
 *  @note 不关中断；上一批 pending=1 时拒绝覆盖以防止撕裂读。
 */
dpc_status_t dpc_param_shadow_publish(dpc_param_shadow_t *shadow, const uint32_t *new_words);

/** @brief 快环轮询并无锁切换新参数；无更新时仅一次标志读取。
 *  @param[in,out] shadow 已初始化实例（仅快环读者调用）。
 *  @param[out] dst_words 可选输出缓冲区；非空时接收切换后的新参数字块。
 *  @return 本拍发生切换返回 1，无待更新参数或未初始化返回 0。
 */
uint32_t dpc_param_shadow_consume(dpc_param_shadow_t *shadow, uint32_t *dst_words);

/** @brief 零拷贝获取当前活动参数槽的只读指针。
 *  @param[in] shadow 已初始化实例（仅快环读者调用）。
 *  @return 当前活动参数字数组指针；无效时返回 NULL。
 */
const uint32_t *dpc_param_shadow_active(const dpc_param_shadow_t *shadow);

#ifdef __cplusplus
}
#endif
#endif
