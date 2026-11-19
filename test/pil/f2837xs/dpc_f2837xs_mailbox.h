/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_f2837xs_mailbox.h
 *  @brief 板级 CPU/CLA 消息布局。每个消息区只有一个写者。
 */
#ifndef DPC_F2837XS_MAILBOX_H
#define DPC_F2837XS_MAILBOX_H

#include "L2/ctrl/controller/dpc_pi_f32.h"

#define DPC_CLA_LOAD 1u
#define DPC_CLA_RUN 2u
#define DPC_CLA_BENCH 3u
#define DPC_TIMING_PAIRS 512u
#define DPC_TIMING_ROUNDS 32u

typedef struct
{
    dpc_pi_f32_t init;
    dpc_f32_t    error;
    uint32_t     command;
    uint32_t     sequence;
} dpc_cla_input_t;

typedef struct
{
    dpc_f32_t output;
    dpc_f32_t integral;
    uint32_t  saturated;
    uint32_t  sequence;
} dpc_cla_output_t;

/* C28x 与 CLA 的 int 和指针布局不同。跨核消息只含 32 位成员。 */
DPC_STATIC_ASSERT(sizeof(dpc_pi_f32_t) * CHAR_BIT == 224, dpc_cla_pi_word_layout);
DPC_STATIC_ASSERT(offsetof(dpc_cla_input_t, sequence) * CHAR_BIT == 288, dpc_cla_seq_word_layout);
DPC_STATIC_ASSERT(sizeof(dpc_cla_output_t) * CHAR_BIT == 128, dpc_cla_out_word_layout);

extern volatile dpc_cla_input_t  dpc_cla_input;
extern volatile dpc_cla_output_t dpc_cla_output;

void dpc_cla_task(void);

#endif
