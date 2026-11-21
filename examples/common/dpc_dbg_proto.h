/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_dbg_proto.h
 *  @brief 跨平台轻量调试帧协议（32 位字封装，兼容 Host / ARM Cortex-A9 / TI C28x）。
 *  @details 面向 dpc_scope_f32 波形导出、dpc_fra_f32 扫频结果导出与 dpc_param_shadow 在线调参，
 *           零动态内存分配，可直接通过串口、RTT、JTAG 内存导出或主机文件读写与 dpck_tools.debug 对接。
 */
#ifndef DPC_DBG_PROTO_H
#define DPC_DBG_PROTO_H

#include "L0/core/dpc_types.h"
#include <stddef.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DPC_DBG_MAGIC 0x4450434Bu
#define DPC_DBG_VERSION 1u
#define DPC_DBG_HDR_WORDS 4u

#define DPC_DBG_TYPE_SCOPE 1u
#define DPC_DBG_TYPE_FRA 2u
#define DPC_DBG_TYPE_PARAM 3u

/** 单频点 FRA 导出结构。 */
typedef struct
{
    dpc_f32_t freq_hz;   /**< 激励频率 [Hz]。 */
    dpc_f32_t mag_db;    /**< 幅值响应 [dB]。 */
    dpc_f32_t phase_deg; /**< 相位响应 [deg]。 */
} dpc_dbg_fra_point_t;

static inline uint32_t dpc_dbg_f32_to_u32(dpc_f32_t value)
{
    uint32_t bits = 0u;
    (void)memcpy(&bits, &value, sizeof(bits));
    return bits;
}

static inline dpc_f32_t dpc_dbg_u32_to_f32(uint32_t bits)
{
    dpc_f32_t value = 0.0f;
    (void)memcpy(&value, &bits, sizeof(value));
    return value;
}

/** @brief 计算 32 位小端字流的 CRC-16/CCITT-FALSE（多平台位宽无关）。 */
static inline uint16_t dpc_dbg_crc16_words(const uint32_t *words, uint32_t count)
{
    uint16_t crc = 0xFFFFu;
    for (uint32_t i = 0u; i < count; ++i)
    {
        uint32_t w = words[i];
        for (uint32_t b = 0u; b < 4u; ++b)
        {
            uint16_t byte = (uint16_t)((w >> (8u * b)) & 0xFFu);
            crc ^= (uint16_t)(byte << 8u);
            for (uint32_t bit = 0u; bit < 8u; ++bit)
            {
                if ((crc & 0x8000u) != 0u)
                {
                    crc = (uint16_t)((crc << 1u) ^ 0x1021u);
                }
                else
                {
                    crc = (uint16_t)(crc << 1u);
                }
            }
        }
    }
    return crc;
}

/** @brief 填充 4 字帧头并计算 CRC-16；调用前须已写入 out_words[4 .. 4+payload_words-1]。 */
static inline uint32_t dpc_dbg_finalize_frame(uint32_t *out_words, uint32_t capacity_words,
                                              uint16_t frame_type, uint16_t seq, uint32_t payload_words)
{
    const uint32_t total = DPC_DBG_HDR_WORDS + payload_words;
    if ((out_words == NULL) || (total > capacity_words))
    {
        return 0u;
    }
    out_words[0] = DPC_DBG_MAGIC;
    out_words[1] = ((uint32_t)DPC_DBG_VERSION << 24u) | ((uint32_t)frame_type << 16u) | (uint32_t)seq;
    out_words[2] = payload_words;
    /* CRC 覆盖 header[1..2] 与全部 payload 字。 */
    uint16_t crc = dpc_dbg_crc16_words(&out_words[1], 2u);
    for (uint32_t i = 0u; i < payload_words; ++i)
    {
        uint32_t w = out_words[DPC_DBG_HDR_WORDS + i];
        for (uint32_t b = 0u; b < 4u; ++b)
        {
            uint16_t byte = (uint16_t)((w >> (8u * b)) & 0xFFu);
            crc ^= (uint16_t)(byte << 8u);
            for (uint32_t bit = 0u; bit < 8u; ++bit)
            {
                crc = ((crc & 0x8000u) != 0u) ? (uint16_t)((crc << 1u) ^ 0x1021u) : (uint16_t)(crc << 1u);
            }
        }
    }
    out_words[3] = (uint32_t)crc;
    return total;
}

/** @brief 打包 PARAM 帧（直接承载 dpc_param_shadow 所需的 uint32_t 参数字块）。 */
static inline uint32_t dpc_dbg_pack_param(uint32_t *out_words, uint32_t capacity_words, uint16_t seq,
                                          uint16_t param_id, const uint32_t *param_words, uint16_t word_count)
{
    const uint32_t payload = 1u + (uint32_t)word_count;
    if ((out_words == NULL) || (param_words == NULL) || (word_count == 0u) ||
        ((DPC_DBG_HDR_WORDS + payload) > capacity_words))
    {
        return 0u;
    }
    out_words[DPC_DBG_HDR_WORDS] = ((uint32_t)param_id << 16u) | (uint32_t)word_count;
    for (uint32_t i = 0u; i < (uint32_t)word_count; ++i)
    {
        out_words[DPC_DBG_HDR_WORDS + 1u + i] = param_words[i];
    }
    return dpc_dbg_finalize_frame(out_words, capacity_words, DPC_DBG_TYPE_PARAM, seq, payload);
}

/** @brief 打包 FRA 扫频点数组为标准 FRA 调试帧。 */
static inline uint32_t dpc_dbg_pack_fra(uint32_t *out_words, uint32_t capacity_words, uint16_t seq,
                                        const dpc_dbg_fra_point_t *points, uint32_t point_count)
{
    const uint32_t payload = 1u + 3u * point_count;
    if ((out_words == NULL) || (points == NULL) || (point_count == 0u) ||
        ((DPC_DBG_HDR_WORDS + payload) > capacity_words))
    {
        return 0u;
    }
    out_words[DPC_DBG_HDR_WORDS] = point_count;
    for (uint32_t i = 0u; i < point_count; ++i)
    {
        const uint32_t base = DPC_DBG_HDR_WORDS + 1u + 3u * i;
        out_words[base]      = dpc_dbg_f32_to_u32(points[i].freq_hz);
        out_words[base + 1u] = dpc_dbg_f32_to_u32(points[i].mag_db);
        out_words[base + 2u] = dpc_dbg_f32_to_u32(points[i].phase_deg);
    }
    return dpc_dbg_finalize_frame(out_words, capacity_words, DPC_DBG_TYPE_FRA, seq, payload);
}

#ifdef DPC_SCOPE_F32_H
/** @brief 将处于 COMPLETE 态的 dpc_scope_f32_t 打包为标准 SCOPE 调试帧。 */
static inline uint32_t dpc_dbg_pack_scope(uint32_t *out_words, uint32_t capacity_words, uint16_t seq,
                                          const dpc_scope_f32_t *scope, dpc_f32_t fs_hz)
{
    if ((out_words == NULL) || (scope == NULL) || (scope->state != DPC_SCOPE_COMPLETE))
    {
        return 0u;
    }
    const uint32_t ch_cnt  = (uint32_t)scope->channel_count;
    const uint32_t depth   = scope->depth;
    const uint32_t payload = 4u + depth * ch_cnt;
    if ((DPC_DBG_HDR_WORDS + payload) > capacity_words)
    {
        return 0u;
    }
    out_words[DPC_DBG_HDR_WORDS]      = (ch_cnt << 16u) | (depth & 0xFFFFu);
    out_words[DPC_DBG_HDR_WORDS + 1u] = ((scope->pre_trigger & 0xFFFFu) << 16u) | (scope->decimation & 0xFFFFu);
    out_words[DPC_DBG_HDR_WORDS + 2u] = dpc_dbg_f32_to_u32(fs_hz);
    out_words[DPC_DBG_HDR_WORDS + 3u] = dpc_dbg_f32_to_u32(scope->trigger_level);
    uint32_t idx = DPC_DBG_HDR_WORDS + 4u;
    for (uint32_t s = 0u; s < depth; ++s)
    {
        for (uint16_t c = 0u; c < scope->channel_count; ++c)
        {
            dpc_f32_t val = 0.0f;
            (void)dpc_scope_read_f32(scope, s, c, &val);
            out_words[idx++] = dpc_dbg_f32_to_u32(val);
        }
    }
    return dpc_dbg_finalize_frame(out_words, capacity_words, DPC_DBG_TYPE_SCOPE, seq, payload);
}
#endif

#ifdef __cplusplus
}
#endif
#endif
