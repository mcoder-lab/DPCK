/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_fra_f32.h。 */
/** @file dpc_fra_f64.h
 *  @brief 同步单频注入/锁相采样 FRA，控制调度器负责逐频点扫描。
 */
#ifndef DPC_FRA_F64_H
#define DPC_FRA_F64_H
#include "L1/math/dpc_trig_f64.h"
#ifdef __cplusplus
extern "C" {
#endif

/** FRA 整周期同步测量参数。 */
typedef struct
{
    dpc_f64_t amplitude;         /**< 正弦扰动幅度 [注入单位]，范围 (0,1e4]。 */
    uint32_t  samples_per_cycle; /**< 每周期采样数 [16,4096]。 */
    uint32_t  cycles;            /**< 完整采样周期数 [1,256]。 */
} dpc_fra_cfg_f64_t;

/** FRA 同步振荡及锁相检波状态。 */
typedef struct
{
    dpc_f64_t amplitude;         /**< 注入幅度。 */
    dpc_f64_t sin_step;          /**< 每拍相角正弦增量。 */
    dpc_f64_t cos_step;          /**< 每拍相角余弦增量。 */
    dpc_f64_t sine;              /**< 当前相角 sin。 */
    dpc_f64_t cosine;            /**< 当前相角 cos。 */
    dpc_f64_t response_sin;      /**< 输出对 sin 参考的累积。 */
    dpc_f64_t response_cos;      /**< 输出对 cos 参考的累积。 */
    dpc_f64_t inv_scale;         /**< 2/(总拍数·注入幅度)。 */
    uint32_t  count;             /**< 已接收样本数。 */
    uint32_t  total;             /**< 精确的整周期总样本数。 */
    uint32_t  ready;             /**< 初始化成功为 1。 */
} dpc_fra_f64_t;

/** FRA 单频点实部/虚部传递增益（相位延迟的虚部为负）。 */
typedef struct
{
    dpc_f64_t real;              /**< H(jω) 实部，输出单位/注入单位。 */
    dpc_f64_t imag;              /**< H(jω) 虚部，输出单位/注入单位。 */
} dpc_fra_result_f64_t;

/** @brief 对整周期采样振荡器初始化；无动态缓冲区。 */
dpc_status_t dpc_fra_init_f64(dpc_fra_f64_t *fra, const dpc_fra_cfg_f64_t *cfg);

/** @brief 获取当前同步激励样本；不改变实例。
 *  @note 在同拍调用 dpc_fra_sample_f64 前获取，须由 BSP 注入到相同采样点。
 */
DPC_FORCE_INLINE dpc_f64_t dpc_fra_injection_f64(const dpc_fra_f64_t *fra)
{
    return fra->amplitude * fra->sine;
}

/** @brief 对当前输出检波并推进一次相位；不执行任何三角函数。
 *  @param[in,out] fra 独占实例。
 *  @param[in] measured 与当前激励同步的有限被测输出。
 *  @return 已完成返回 1，未完成返回 0；完成后不会再次累加。
 */
DPC_FORCE_INLINE uint32_t dpc_fra_sample_f64(dpc_fra_f64_t *fra, dpc_f64_t measured)
{
    if (fra->count >= fra->total)
    {
        return 1u;
    }
    fra->response_sin += measured * fra->sine;
    fra->response_cos += measured * fra->cosine;
    const dpc_f64_t sin_next = fra->sine * fra->cos_step + fra->cosine * fra->sin_step;
    const dpc_f64_t cos_next = fra->cosine * fra->cos_step - fra->sine * fra->sin_step;
    fra->sine                = sin_next;
    fra->cosine              = cos_next;
    ++fra->count;
    /* 每 256 拍做一次一阶单位圆幅度校正，防止百万点 FRA 振荡器
     * 在 f32 中因旋转矩阵的舍入误差而逐渐放大/衰减。
     * 仅使用乘加；不在实时路径调用开方、除法或三角函数。
     */
    if ((fra->count & 255u) == 0u)
    {
        const dpc_f64_t norm2      = fra->sine * fra->sine + fra->cosine * fra->cosine;
        const dpc_f64_t correction = 1.5 - 0.5 * norm2;
        fra->sine *= correction;
        fra->cosine *= correction;
    }
    return (fra->count >= fra->total) ? 1u : 0u;
}

/** @brief 在完成全部整周期同步采样后提取复数增益。 */
dpc_status_t dpc_fra_finish_f64(const dpc_fra_f64_t *fra, dpc_fra_result_f64_t *result);


/** @brief 清 FRA 振荡器和同步检波历史，不修改扫描点系数。
 *  @param[in,out] fra 有效实例。
 */
void dpc_fra_reset_f64(dpc_fra_f64_t *fra);
/** @brief 校验同步测量点后运行原 FRA 快环。
 *  @param[in,out] fra 独占实例。
 *  @param[in] measured 有限测量值 [-1e4,1e4]。
 *  @param[out] done 采样完成标志，错误归零。
 *  @return DPC_OK / DPC_ERR_STATE / DPC_ERR_RANGE / DPC_ERR_PARAM。
 *  @note 不自动管理设备激励安全授权。
 */
dpc_status_t dpc_fra_sample_checked_f64(dpc_fra_f64_t *fra,
                                         dpc_f64_t measured, uint16_t *done);

#ifdef __cplusplus
}
#endif
#endif
