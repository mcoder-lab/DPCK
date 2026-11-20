/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_param_shadow.c
 *  @brief 基于双缓冲与 L0 内存屏障的跨上下文无锁参数影子实现。
 */
#include "L3/app/common/dpc_param_shadow.h"
#include <stddef.h>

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

const uint32_t *dpc_param_shadow_active(const dpc_param_shadow_t *shadow)
{
    if ((shadow == NULL) || (shadow->ready == 0u))
    {
        return NULL;
    }
    return shadow->buffers[shadow->active_idx & 1u];
}
