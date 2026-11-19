/* SPDX-License-Identifier: Apache-2.0 */
#ifndef DPC_M2_GRID_CHECKS_H
#define DPC_M2_GRID_CHECKS_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

uint32_t dpc_test_m2_grid_golden(void);
uint32_t dpc_test_m2_grid_contracts(void);
uint32_t dpc_test_m2_grid_waveforms(void);
uint32_t dpc_test_m2_grid_long_run(void);

#ifdef __cplusplus
}
#endif
#endif
