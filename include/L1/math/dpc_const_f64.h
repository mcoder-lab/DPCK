/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_const_f32.h。 */
/** @file dpc_const_f64.h
 *  @brief 双精度数学常量和历史角度常量兼容别名。
 */
#ifndef DPC_CONST_F64_H
#define DPC_CONST_F64_H

#include "L0/core/dpc_types.h"

/** 圆周率 [rad]。 */
#define DPC_PI_F64 3.1415926535897932
/** 两倍圆周率 [rad]。 */
#define DPC_TWO_PI_F64 6.2831853071795865
/** 半圆周率 [rad]。 */
#define DPC_HALF_PI_F64 1.5707963267948966
/** 度至弧度系数 [rad/deg]。 */
#define DPC_DEG_TO_RAD_F64 0.017453292519943295
/** 弧度至度系数 [deg/rad]。 */
#define DPC_RAD_TO_DEG_F64 57.295779513082321
/** 无量纲 1/sqrt(2)。 */
#define DPC_INV_SQRT2_F64 0.70710678118654752
/** 无量纲 sqrt(3)。 */
#define DPC_SQRT3_F64 1.7320508075688772

/* 保留已公开的角度常量名，不改变 L2/L3 调用者源级接口。 */
#define DPC_M_PI_F64 DPC_PI_F64
#define DPC_M_TWO_PI_F64 DPC_TWO_PI_F64
#define DPC_M_HALF_PI_F64 DPC_HALF_PI_F64

#endif
