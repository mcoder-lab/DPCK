/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file    dpc_f2837xs_cla.h
 * @brief   TI TMS320F2837xS CLA1 协处理器程序/数据 LSx RAM 映射与硬件触发绑定驱动。
 */
#ifndef DPC_F2837XS_CLA_H
#define DPC_F2837XS_CLA_H

#include "L0/core/dpc_types.h"
#include "dpc_f2837xs_regs.h"

#ifdef __cplusplus
extern "C" {
#endif

/** CLA 任务入口函数指针类型。 */
typedef void (*dpc_f2837xs_cla_task_fn_t)(void);

/** @brief 硬件清零 LS1 数据 RAM、搬运 Cla1Prog/Cla1Const、移交 LSx 所有权并绑定 Task 1 触发源。 */
void dpc_f2837xs_cla_init_task1(dpc_f2837xs_cla_task_fn_t task1_fn, uint32_t trig_src, uint16_t claim_ls0_for_cla);

#ifdef __cplusplus
}
#endif

#endif /* DPC_F2837XS_CLA_H */
