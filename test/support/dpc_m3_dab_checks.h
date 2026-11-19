/* SPDX-License-Identifier: Apache-2.0 */
#ifndef DPC_M3_DAB_CHECKS_H
#define DPC_M3_DAB_CHECKS_H
#include "L0/core/dpc_types.h"
#ifdef __cplusplus
extern "C" {
#endif
uint32_t dpc_test_m3_modulation(void);
uint32_t dpc_test_m3_fra(void);
uint32_t dpc_test_m3_dab_contracts(void);
uint32_t dpc_test_m3_dab_sil(void);
#ifdef __cplusplus
}
#endif
#endif
