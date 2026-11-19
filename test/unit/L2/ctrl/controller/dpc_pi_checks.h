/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_pi_checks.h
 *  @brief 主机、目标和 QEMU 共用的 PI 回归入口。返回 0 表示通过。
 */
#ifndef DPC_PI_CHECKS_H
#define DPC_PI_CHECKS_H

#include <stdint.h>

uint32_t dpc_test_pi_golden(void);
uint32_t dpc_test_pi_contracts(void);
uint32_t dpc_test_pi_long_run(void);
uint32_t dpc_test_port(void);

#endif
