/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_config_check.h
 *  @brief 校验目标编译器与 Kconfig 生成的配置。
 */
#ifndef DPC_CONFIG_CHECK_H
#define DPC_CONFIG_CHECK_H

#include "L0/core/dpc_config.h"
#include <limits.h>

#if (DPC_CFG_PLATFORM_HOST + DPC_CFG_PLATFORM_ZYNQ7000 + DPC_CFG_PLATFORM_F2837XS + DPC_CFG_PLATFORM_CORTEX_M) != 1
#error "Select exactly one DPCK platform"
#endif
#if (DPC_CFG_BACKEND_TRIG_LIBM + DPC_CFG_BACKEND_TRIG_POLY + DPC_CFG_BACKEND_TRIG_TMU) != 1
#error "Select exactly one DPCK f32 trigonometric backend"
#endif

#if (DPC_CFG_SAFE_DENORMAL != 0) && (DPC_CFG_SAFE_DENORMAL != 1)
#error "DPC_CFG_SAFE_DENORMAL must be 0 or 1"
#endif

#if (DPC_CFG_DEBUG_ASSERT_LEVEL < 0) || (DPC_CFG_DEBUG_ASSERT_LEVEL > 2)
#error "DPC_CFG_DEBUG_ASSERT_LEVEL must be within 0..2"
#endif

#if DPC_CFG_BACKEND_TRIG_TMU && !DPC_CFG_PLATFORM_F2837XS
#error "TMU backend requires the F28377S platform"
#endif


#if defined(__TMS320C28XX_CLA__) || defined(__TMS320C28XX_CLA1__)
#define DPC_TARGET_CLA 1
#else
#define DPC_TARGET_CLA 0
#endif

#if DPC_CFG_PLATFORM_F2837XS
#if !defined(__TMS320C2000__) || !defined(__TI_EABI__) || CHAR_BIT != 16
#error "F28377S requires TI C2000 CGT with EABI and 16-bit addressable units"
#endif
#if DPC_TARGET_CLA
#if !DPC_CFG_ENABLE_CLA || !defined(__TMS320C28XX_CLA1__)
#error "The F28377S CLA build requires enabled CLA type 1"
#endif
#else
#if !defined(__TMS320C28XX_FPU32__)
#error "Compile F28377S CPU code with --float_support=fpu32"
#endif
#if DPC_CFG_BACKEND_TRIG_TMU && !defined(__TMS320C28XX_TMU__)
#error "Compile the selected TMU backend with --tmu_support=tmu0"
#endif
#endif
#elif DPC_CFG_PLATFORM_ZYNQ7000
#if !defined(__ARM_ARCH_7A__) || !defined(__ARM_PCS_VFP)
#error "Zynq-7000 requires ARMv7-A hardware floating-point ABI"
#endif
#elif DPC_CFG_PLATFORM_CORTEX_M
#if !defined(__ARM_ARCH_7EM__) && !defined(__ARM_ARCH_7M__) && !defined(__ARM_ARCH_8M_MAIN__)
#error "Cortex-M platform requires ARMv7-M, ARMv7E-M, or ARMv8-M compiler target"
#endif
#if !defined(__ARM_PCS_VFP) && !defined(__VFP_FP__) && !defined(__ARMVFP__)
#error "Cortex-M platform requires hardware FPU hard-float ABI (-mfloat-abi=hard)"
#endif
#if DPC_CFG_CORTEX_M_M7F_DP && defined(__ARM_FP) && ((__ARM_FP & 8) == 0)
#error "Cortex-M7F DP requires double-precision FPU (-mfpu=fpv5-d16)"
#endif
#elif defined(__TMS320C2000__) || defined(__ARM_ARCH_7A__) || defined(__ARM_ARCH_7EM__) || defined(__ARM_ARCH_7M__)
#error "The compiler target does not match the DPCK host configuration"
#endif

#if DPC_CFG_CLA_MOD_PI && (!DPC_CFG_MOD_PI || !DPC_CFG_ENABLE_CLA)
#error "CLA PI requires enabled CLA and CPU PI"
#endif

#endif
