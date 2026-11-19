/* SPDX-License-Identifier: Apache-2.0 */
#ifndef DPC_M3_FULL_CHECKS_H
#define DPC_M3_FULL_CHECKS_H
#include "L0/core/dpc_types.h"
#ifdef __cplusplus
extern "C" {
#endif
uint32_t dpc_test_m3_eps(void);
uint32_t dpc_test_m3_llc(void);
uint32_t dpc_test_m3_totem_pfc(void);
uint32_t dpc_test_m3_grid_tie(void);
uint32_t dpc_test_m3_motor_ident(void);
uint32_t dpc_test_m3_fra_sweep(void);
#ifdef __cplusplus
}
#endif
#endif
