/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_pi_f32.h。 */
/** @file dpc_pi_f64.h
 *  @brief 双精度并联 PI，后向欧拉与条件积分抗饱和。
 *  @details I* = I[n-1] + Ki·Ts·e[n]，u* = Kp·e[n] + I*。
 *           仅在积分变化不会加深输出饱和时提交 I*。
 *           适用于有界误差的电流、电压、速度环。需要微分时使用 PID。
 *  @par 参考文献
 *  K. J. Åström and T. Hägglund, Advanced PID Control, ISA, 2006.
 */
#ifndef DPC_PI_F64_H
#define DPC_PI_F64_H

#include "L0/core/dpc_assert.h"
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/** PI 连续域参数。全部成员由调用方写入。 */
typedef struct
{
    dpc_f64_t kp;            /**< 比例增益 [输出单位/误差单位]，有限且 ≥ 0。 */
    dpc_f64_t ki;            /**< 积分增益 [输出单位/(误差单位·s)]，有限且 ≥ 0。 */
    dpc_f64_t ts;            /**< 采样周期 [s]，有限且 > 0，等于实际调用周期。 */
    dpc_f64_t out_min;       /**< 输出下限 [输出单位]，有限且 < out_max。 */
    dpc_f64_t out_max;       /**< 输出上限 [输出单位]，有限且 > out_min。 */
} dpc_pi_cfg_f64_t;

/** PI 离散系数和运行状态。全部成员由库写入，调用方可读。 */
typedef struct
{
    dpc_f64_t kp;            /**< 比例增益 [输出单位/误差单位]，有限且 ≥ 0。 */
    dpc_f64_t ki_ts;         /**< 离散积分增益 [输出单位/误差单位]，有限且 ≥ 0。 */
    dpc_f64_t out_min;       /**< 输出下限 [输出单位]。 */
    dpc_f64_t out_max;       /**< 输出上限 [输出单位]。 */
    dpc_f64_t integ;         /**< 积分状态 [输出单位]，范围 [min(0, out_min), max(0, out_max)]。 */
    dpc_f64_t out;           /**< 最近输出 [输出单位]，范围 [out_min, out_max]。 */
    uint32_t  is_saturated;  /**< 输出发生限幅时为 1，其余为 0。 */
} dpc_pi_f64_t;

#if !DPC_TARGET_CLA
/**
 * @brief 初始化 PI，校验参数、计算离散系数并设置安全初始输出。
 * @param[out] pi 实例，必须指向可写存储。
 * @param[in] cfg 连续域参数，必须满足结构体成员的范围。
 * @return DPC_OK、DPC_ERR_PARAM（空指针或非有限参数）或 DPC_ERR_RANGE。
 * @note 仅初始化阶段，执行时间有界。不同实例可并行调用。
 *       pi 可写时，失败将其清为零输出状态。调用方须检查返回码。
 */
dpc_status_t dpc_pi_init_f64(dpc_pi_f64_t *pi, const dpc_pi_cfg_f64_t *cfg);

/**
 * @brief 在线更新 PI 增益与限幅并保持积分状态连续（不重算积分）。
 * @param[in,out] pi 已初始化实例，失败时保留旧配置与状态不变。
 * @param[in] cfg 新的连续域参数。
 * @return DPC_OK、DPC_ERR_PARAM 或 DPC_ERR_RANGE。
 * @note 误差为零时输出无跳变；非零误差下修改 Kp 时，输出随 (Kp_new - Kp_old)·err 变化。
 *       若需在非零误差下保持输出连续，请改用 dpc_pi_update_cfg_bumpless_f64。
 */
dpc_status_t dpc_pi_update_cfg_f64(dpc_pi_f64_t *pi, const dpc_pi_cfg_f64_t *cfg);

/**
 * @brief 在给定当前误差下无扰在线更新 PI 增益与限幅，严格保持积分不变式。
 * @param[in,out] pi 已初始化实例，失败时保留旧配置与状态不变。
 * @param[in] cfg 新的连续域参数。
 * @param[in] current_err 当前拍有限误差；用于反算新积分初值以抵消比例项跳变。
 * @return DPC_OK、DPC_ERR_PARAM 或 DPC_ERR_RANGE（含 Kp_new·current_err 非有限时）。
 * @note 反算后的积分严格钳位在 [min(0, out_min), max(0, out_max)] 内以维持快环抗饱和不变式；
 *       当 |Kp_new·current_err| 超出输出边界时，输出将被合理钳位至可达范围。
 */
dpc_status_t dpc_pi_update_cfg_bumpless_f64(dpc_pi_f64_t *pi, const dpc_pi_cfg_f64_t *cfg, dpc_f64_t current_err);

/**
 * @brief 以预期输出复位积分状态，用于启动或切换。
 * @param[in,out] pi 已初始化实例。
 * @param[in] preset 预置输出 [输出单位]，限幅至输出范围。非有限值按 0 处理。
 * @note 任意上下文，执行时间有界。同一实例由唯一上下文写入。
 *       预置值对应误差为零的工况。
 */
void dpc_pi_reset_f64(dpc_pi_f64_t *pi, dpc_f64_t preset);
#endif

/**
 * @brief 执行一拍并联 PI 和条件积分。
 * @param[in,out] pi 已初始化实例。CPU 上由 BSP 在任务启动前完整发布。
 * @param[in] err 参考值减反馈值 [误差单位]，有限。乘积和加和必须在浮点范围内。
 * @return 控制输出 [输出单位]，范围 [out_min, out_max]。
 * @note 快速中断或 CLA 任务。无循环、除法或外部调用，执行时间有界。
 *       不同实例可并行调用。同一实例只允许一个写者。MISRA 偏离 DEV-01。
 */
DPC_FORCE_INLINE dpc_f64_t dpc_pi_run_f64(dpc_pi_f64_t *pi, dpc_f64_t err)
{
    DPC_ASSERT(pi != NULL);

    const dpc_f64_t integral  = pi->integ + pi->ki_ts * err;
    const dpc_f64_t raw       = pi->kp * err + integral;
    dpc_f64_t       output    = raw;
    uint32_t        saturated = 0u;

    /* Kp、Ki 均非负，P 项和积分增量与误差同向。
     * 正误差时 I* ≤ u*，负误差时 I* ≥ u*。只提交未饱和或向退出饱和方向
     * 移动的 I*，自然维持积分界，免去每拍额外的两次限幅判断。
     */
    if (raw > pi->out_max)
    {
        output    = pi->out_max;
        saturated = 1u;
        /* Ki 非负。只有负误差能让积分量向退出上饱和的方向变化。 */
        if (err < 0.0)
        {
            pi->integ = integral;
        }
    }
    else if (raw < pi->out_min)
    {
        output    = pi->out_min;
        saturated = 1u;
        if (err > 0.0)
        {
            pi->integ = integral;
        }
    }
    else
    {
        pi->integ = integral;
    }

    pi->out          = output;
    pi->is_saturated = saturated;
    return output;
}

#if !DPC_TARGET_CLA

/** 高级 PI 抗饱和选项，不修改原 dpc_pi_run_f64 的默认条件积分。 */
#define DPC_PI_AW_CONDITIONAL 0u
#define DPC_PI_AW_CLAMP 1u
#define DPC_PI_AW_BACKCALC 2u

/** 独立高级 PI：原 dpc_pi_f64_t ABI 不变。 */
typedef struct
{
    dpc_f64_t kp;            /**< 比例增益。 */
    dpc_f64_t ki_ts;         /**< 积分单拍增益。 */
    dpc_f64_t tracking;      /**< 反算跟踪系数 [0,1]。 */
    dpc_f64_t out_min;       /**< 输出下限。 */
    dpc_f64_t out_max;       /**< 输出上限。 */
    dpc_f64_t integ;         /**< 积分状态。 */
    dpc_f64_t out;           /**< 上拍输出。 */
    uint16_t  mode;          /**< DPC_PI_AW_*。 */
    uint16_t  frozen;        /**< 积分冻结标志。 */
    uint16_t  track_pending; /**< 跟踪后下一拍不累计积分。 */
} dpc_pi_adv_f64_t;

/** @brief 按原 PI 参数初始化独立高级 PI。
 *  @param[out] adv 实例，失败清零。
 *  @param[in] cfg 原 PI 连续参数。
 *  @param[in] mode 条件积分/积分钳位/回算。
 *  @param[in] tracking 回算系数 [0,1]，仅回算模式使用。
 *  @return DPC_OK、DPC_ERR_PARAM 或 DPC_ERR_RANGE。
 */
dpc_status_t dpc_pi_adv_init_f64(dpc_pi_adv_f64_t *adv, const dpc_pi_cfg_f64_t *cfg,
                                 uint16_t mode, dpc_f64_t tracking);

/** @brief 高级 PI 快速单拍，行为取决于 mode。
 *  @param[in,out] adv 独占有效状态。
 *  @param[in] error 有限误差；调用方保证中间乘加可表示。
 *  @return 经输出限制的反馈命令。
 *  @note 固定工作量，不存在除法或窗口重算。
 */
dpc_f64_t dpc_pi_adv_run_f64(dpc_pi_adv_f64_t *adv, dpc_f64_t error);

/** @brief 无扰跟踪已施加输出并重置积分状态。
 *  @param[in,out] adv 已初始化实例。
 *  @param[in] error 当前有限误差。
 *  @param[in] applied 实际有限执行输出，限制到输出边界。
 *  @note 下一次相同误差输入的运行拍跳过一次积分，严格衔接预置输出。
 */
void dpc_pi_adv_track_f64(dpc_pi_adv_f64_t *adv, dpc_f64_t error, dpc_f64_t applied);

/** @brief 动态更新输出上下界并夹持现有输出。
 *  @param[in,out] adv 已初始化实例。
 *  @param[in] lower 有限下界，≥-1e6。
 *  @param[in] upper 有限上界，≤1e6。
 *  @return DPC_OK、DPC_ERR_PARAM 或 DPC_ERR_RANGE。
 *  @note 调用方必须与控制任务同步更新边界。
 */
dpc_status_t dpc_pi_adv_limits_f64(dpc_pi_adv_f64_t *adv, dpc_f64_t lower, dpc_f64_t upper);

/** @brief 禁止或恢复积分。
 *  @param[in,out] adv 独占实例。
 *  @param[in] frozen 0 允许，非零冻结。
 */
void dpc_pi_adv_freeze_f64(dpc_pi_adv_f64_t *adv, uint16_t frozen);

/** @brief 在线更新高级 PI 增益与输出限幅，保留积分与模式状态（非零误差无扰衔接请配合 track）。
 *  @param[in,out] adv 已初始化实例；失败时保持原配置和状态不变。
 *  @param[in] cfg 新的连续域参数。
 *  @return DPC_OK、DPC_ERR_PARAM 或 DPC_ERR_RANGE。
 */
dpc_status_t dpc_pi_adv_update_cfg_f64(dpc_pi_adv_f64_t *adv, const dpc_pi_cfg_f64_t *cfg);

#endif

#ifdef __cplusplus
}
#endif
#endif
