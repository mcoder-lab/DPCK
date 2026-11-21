/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck_cla_shared.h
 *  @brief TMS320F28377S CPU1 与 CLA1 共享消息 RAM 接口（定宽 32 位字段，无指针）。
 */
#ifndef DPCK_CLA_SHARED_H
#define DPCK_CLA_SHARED_H

#include "L2/ctrl/controller/dpc_pi_f32.h"
#include "L3/app/motor/foc/dpc_foc_current_f32.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DPCK_CLA_CMD_LOAD_PI  1u
#define DPCK_CLA_CMD_RUN_PI   2u
#define DPCK_CLA_CMD_LOAD_FOC 3u
#define DPCK_CLA_CMD_RUN_FOC  4u

typedef struct
{
    uint32_t                  command;
    uint32_t                  sequence;
    dpc_f32_t                 pi_error;
    dpc_pi_f32_t              pi_init;
    dpc_foc_current_f32_t     foc_init;
    dpc_foc_current_in_f32_t  foc_in;
} dpck_cpu_to_cla_t;

typedef struct
{
    uint32_t                  sequence;
    dpc_f32_t                 pi_out;
    dpc_foc_current_out_f32_t foc_out;
} dpck_cla_to_cpu_t;

extern volatile dpck_cpu_to_cla_t g_cpu_to_cla;
extern volatile dpck_cla_to_cpu_t g_cla_to_cpu;

#if defined(__TMS320C28XX_CLA__)
__interrupt void Cla1Task1(void);
#endif

#ifdef __cplusplus
}
#endif
#endif
