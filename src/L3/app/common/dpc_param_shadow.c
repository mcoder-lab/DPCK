/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_param_shadow.c
 *  @brief 基于双缓冲与 L0 内存屏障的跨上下文无锁参数影子实现。
 *  @details
 *    单写者（后台任务/通信协议栈）调 publish() 写非激活槽并经内存屏障置 pending=1；
 *    单读者（快环 ISR）调 consume() 经内存屏障切换 active_idx 并清 pending=0。
 *    使用 uint32_t 定宽字数组保证在 TI C28x（16 位 char）与 ARM Cortex-A9/M7 均无撕裂。
 */
#include "L3/app/common/dpc_param_shadow.h"
#include <stddef.h>

/** @brief 初始化双缓冲无锁参数影子实例，并将初始参数镜像写入两槽。
 *  @details 两槽同时灌入初值后执行内存屏障再置 ready=1，确保快环首拍即可无锁读取。
 *  @param[out] shadow        参数影子实例指针（不可为 NULL）。
 *  @param[in]  initial_words 初始 32 位定宽参数字数组（可承载 memcpy 打包的 f32/整数）。
 *  @param[in]  word_count    参数字数量，范围 [1, DPC_PARAM_SHADOW_MAX_WORDS]。
 *  @return DPC_OK 成功；DPC_ERR_PARAM 空指针；DPC_ERR_RANGE 字数越界。
 *  @note 初始化阶段在开启快环中断前调用。
 */
dpc_status_t dpc_param_shadow_init(dpc_param_shadow_t *shadow, const uint32_t *initial_words, uint32_t word_count)
{
    if (shadow == NULL)
    {
        return DPC_ERR_PARAM;
    }
    static const dpc_param_shadow_t empty = {0};
    *shadow                               = empty;
    if (initial_words == NULL)
    {
        return DPC_ERR_PARAM;
    }
    if ((word_count == 0u) || (word_count > DPC_PARAM_SHADOW_MAX_WORDS))
    {
        return DPC_ERR_RANGE;
    }
    for (uint32_t i = 0u; i < word_count; ++i)
    {
        shadow->buffers[0][i] = initial_words[i];
        shadow->buffers[1][i] = initial_words[i];
    }
    shadow->word_count = word_count;
    shadow->active_idx = 0u;
    shadow->pending    = 0u;
    shadow->generation = 0u;
    DPC_MEM_BARRIER();
    shadow->ready = 1u;
    return DPC_OK;
}

/** @brief 由后台单写者将新参数写入非激活影子槽并原子发布更新请求。
 *  @details 若上一批参数尚未被快环消费（pending!=0），立即返回 DPC_ERR_STATE 防止覆盖撕裂。
 *  @param[in,out] shadow    已初始化的参数影子实例。
 *  @param[in]     new_words 新参数字数组，长度须与初始化 word_count 一致。
 *  @return DPC_OK 发布成功；DPC_ERR_PARAM 空指针；DPC_ERR_STATE 未初始化或上一批待消费。
 *  @note 仅允许单一后台上下文调用（SPSC 写者契约）。
 */
dpc_status_t dpc_param_shadow_publish(dpc_param_shadow_t *shadow, const uint32_t *new_words)
{
    if ((shadow == NULL) || (new_words == NULL))
    {
        return DPC_ERR_PARAM;
    }
    if ((shadow->ready == 0u) || (shadow->pending != 0u))
    {
        return DPC_ERR_STATE;
    }
    const uint32_t next_idx = shadow->active_idx ^ 1u;
    for (uint32_t i = 0u; i < shadow->word_count; ++i)
    {
        shadow->buffers[next_idx][i] = new_words[i];
    }
    /* 先写完影子槽数据并执行内存屏障，再置待更新标志，防止乱序可见。 */
    DPC_MEM_BARRIER();
    shadow->pending = 1u;
    return DPC_OK;
}

/** @brief 由快环 ISR 单读者检查并原子消费后台发布的新参数槽。
 *  @details 无待更新参数时 O(1) 直接返回 0；有更新时翻槽、递增 generation、可选拷贝并清 pending。
 *  @param[in,out] shadow    已初始化的参数影子实例。
 *  @param[out]    dst_words 可选接收缓冲区（传 NULL 表示只翻槽不拷贝，后续经 active() 直读）。
 *  @return 1 本拍完成参数切换；0 无待更新或实例未就绪。
 *  @note 仅允许单一快环 ISR 上下文调用（SPSC 读者契约），无需关中断。
 */
uint32_t dpc_param_shadow_consume(dpc_param_shadow_t *shadow, uint32_t *dst_words)
{
    if ((shadow == NULL) || (shadow->ready == 0u) || (shadow->pending == 0u))
    {
        return 0u;
    }
    /* 读取 pending=1 后执行内存屏障，确保可见后台全部写入数据。 */
    DPC_MEM_BARRIER();
    const uint32_t next_idx = shadow->active_idx ^ 1u;
    shadow->active_idx      = next_idx;
    if (shadow->generation < UINT32_MAX)
    {
        ++shadow->generation;
    }
    if (dst_words != NULL)
    {
        for (uint32_t i = 0u; i < shadow->word_count; ++i)
        {
            dst_words[i] = shadow->buffers[next_idx][i];
        }
    }
    /* 切换完成后屏障清标志，允许后台准备下一批参数。 */
    DPC_MEM_BARRIER();
    shadow->pending = 0u;
    return 1u;
}

/** @brief 获取当前激活参数槽的只读指针（零拷贝访问）。
 *  @param[in] shadow 已初始化的参数影子实例。
 *  @return 当前激活槽首地址；实例为空或未初始化返回 NULL。
 *  @note 快环内使用最安全；后台读取时不得与 consume() 并发抢占。
 */
const uint32_t *dpc_param_shadow_active(const dpc_param_shadow_t *shadow)
{
    if ((shadow == NULL) || (shadow->ready == 0u))
    {
        return NULL;
    }
    return shadow->buffers[shadow->active_idx & 1u];
}
