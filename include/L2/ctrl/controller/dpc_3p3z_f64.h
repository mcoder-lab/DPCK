/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_3p3z_f32.h。 */
/** @file dpc_3p3z_f64.h
 *  @brief 分母首项为 1 的 3P3Z 限幅补偿器。
 */
#ifndef DPC_3P3Z_F64_H
#define DPC_3P3Z_F64_H

#include "L0/core/dpc_assert.h"
#include "L1/math/dpc_basic_f64.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/** 数字补偿器系数，分母为 1 + Σ ai·z⁻ⁱ。 */
typedef struct
{
    dpc_f64_t b[4];              /**< 分子系数，单位为输出单位 / 输入单位。 */
    dpc_f64_t a[3];              /**< 分母 z⁻¹ 至 z⁻3 的无量纲系数。 */
    dpc_f64_t out_min;           /**< 输出下限，有限且严格小于上限。 */
    dpc_f64_t out_max;           /**< 输出上限，有限。 */
} dpc_3p3z_cfg_f64_t;

/** 3P3Z 转置直接型实例。 */
typedef struct
{
    dpc_3p3z_cfg_f64_t cfg;      /**< 通过检查的离散系数。 */
    dpc_f64_t          state[3]; /**< 延时状态，单位同输出。 */
} dpc_3p3z_f64_t;

#if !DPC_TARGET_CLA
/** @brief 装载离散系数并清零历史。
 *  @param[out] ctrl 实例，失败时清零。
 *  @param[in] cfg 系数与限幅。可包含数字积分极点。离散闭环稳定性由设计者验证。
 *  @return 状态码。
 *  @note 初始化阶段。系数绝对值上限为 1e6。
 */
dpc_status_t dpc_3p3z_init_f64(dpc_3p3z_f64_t *ctrl, const dpc_3p3z_cfg_f64_t *cfg);
#endif

/** @brief 计算本拍输出，不写延时状态。
 *  @param[in] ctrl 已初始化实例。
 *  @param[in] error 有限误差，输入单位，中间量必须可表示。
 *  @return 当前限幅命令。
 *  @note 快速环，在 PWM 更新之前调用。
 */
DPC_FORCE_INLINE dpc_f64_t dpc_3p3z_run_immediate_f64(const dpc_3p3z_f64_t *ctrl, dpc_f64_t error)
{
    DPC_ASSERT(ctrl != NULL);
    return dpc_clamp_f64(ctrl->cfg.b[0] * error + ctrl->state[0], ctrl->cfg.out_min, ctrl->cfg.out_max);
}

/** @brief 提交本拍输入和实际输出，预计算下一拍。
 *  @param[in,out] ctrl 独占实例。
 *  @param[in] error 与 immediate 同拍的误差。
 *  @param[in] applied 实际施加的有限输出，单位同输出。
 *  @note 快速环，每拍一次；通常在 PWM 更新之后调用。
 */
DPC_FORCE_INLINE void dpc_3p3z_precompute_f64(dpc_3p3z_f64_t *ctrl, dpc_f64_t error, dpc_f64_t applied)
{
    DPC_ASSERT(ctrl != NULL);
    /* 反馈实际输出，使后级限幅也进入差分方程，不累计未施加的命令。 */
    ctrl->state[0] = ctrl->cfg.b[1] * error - ctrl->cfg.a[0] * applied + ctrl->state[1];
    ctrl->state[1] = ctrl->cfg.b[2] * error - ctrl->cfg.a[1] * applied + ctrl->state[2];
    ctrl->state[2] = ctrl->cfg.b[3] * error - ctrl->cfg.a[2] * applied;
}

/** @brief 在一个上下文中完成两阶段运算。
 *  @param[in,out] ctrl 独占实例。
 *  @param[in] error 有限误差，范围同 immediate 的输入约定。
 *  @return 限幅输出。
 *  @note 快速环，调用者随后施加返回的命令。
 */
DPC_FORCE_INLINE dpc_f64_t dpc_3p3z_run_f64(dpc_3p3z_f64_t *ctrl, dpc_f64_t error)
{
    const dpc_f64_t out = dpc_3p3z_run_immediate_f64(ctrl, error);
    dpc_3p3z_precompute_f64(ctrl, error, out);
    return out;
}

/** @brief 预置实际已施加输出，不改变离散系数。
 *  @param[in,out] ctrl 有效独占实例。
 *  @param[in] error 当前有限误差、差分乘积可表示。
 *  @param[in] applied 有限实际施加输出，由本层限幅。
 *  @note 在停止或同步切换时调用；下一次 immediate 返回预置施加值。
 */
void dpc_3p3z_track_f64(dpc_3p3z_f64_t *ctrl, dpc_f64_t error, dpc_f64_t applied);

/** @brief 切换系数并显式清状态，不保证自动无扰。
 *  @param[out] ctrl 有效实例；失败时清零。
 *  @param[in] cfg 有限新系数。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_3p3z_set_cfg_f64(dpc_3p3z_f64_t *ctrl, const dpc_3p3z_cfg_f64_t *cfg);

/** @brief 无扰在线更新 3P3Z 系数与限幅，保留延时状态 state[]。
 *  @param[in,out] ctrl 已初始化实例；失败时保持原系数和状态不变。
 *  @param[in] cfg 新的离散系数。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_3p3z_update_cfg_f64(dpc_3p3z_f64_t *ctrl, const dpc_3p3z_cfg_f64_t *cfg);

#ifdef __cplusplus
}
#endif
#endif
