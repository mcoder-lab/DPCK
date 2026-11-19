/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck.h
 *  @brief 确定当前配置下可用的公共接口。
 */
#ifndef DPCK_H
#define DPCK_H

#include "L0/core/dpc_types.h"
#include "L0/core/dpc_version.h"

#if DPC_CFG_MOD_BASIC
#include "L1/math/dpc_basic_f32.h"
#endif
#if DPC_CFG_MOD_PI
#include "L2/ctrl/controller/dpc_pi.h"
#endif

#endif
