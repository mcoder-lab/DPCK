/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_cla_pi_f32.h
 *  @brief CLA 对象库的 PI 接口。
 */
#ifndef DPC_CLA_PI_F32_H
#define DPC_CLA_PI_F32_H

#include "L2/ctrl/controller/dpc_pi_f32.h"

#if DPC_TARGET_CLA
/**
 * @brief 在 CLA 上执行一拍 PI。
 * @param[in,out] pi 由 CLA 任务独占的实例，已装入有效系数和状态。
 * @param[in] error 有限误差 [误差单位]，满足 PI 运行接口范围约束。
 * @return 有限控制输出 [输出单位]，已限幅。
 * @note CLA 任务上下文，执行时间有界。不同实例可独立调用。
 */
dpc_f32_t dpc_cla_pi_run_f32(dpc_pi_f32_t *pi, dpc_f32_t error);
#endif
#endif
