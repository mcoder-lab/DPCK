/* SPDX-License-Identifier: Apache-2.0 */
#ifndef DPC_M2_CONTROL_CHECKS_H
#define DPC_M2_CONTROL_CHECKS_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

uint32_t dpc_test_m2_control_golden(void);
uint32_t dpc_test_m2_control_contracts(void);
uint32_t dpc_test_m2_control_dynamics(void);

#ifdef __cplusplus
}
#endif
#endif
