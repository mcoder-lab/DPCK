/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_burst_f32.h。 */
/** @file dpc_burst_f64.h
 *  @brief 轻载 Burst 门控，含迟滞、最小驻留、显式复位与安全步进。
 */
#ifndef DPC_BURST_F64_H
#define DPC_BURST_F64_H
#include "L0/core/dpc_types.h"
#ifdef __cplusplus
extern "C" {
#endif

/** 轻载归一化负载门限及最小停留拍数。 */
typedef struct
{
    dpc_f64_t enter_off; /**< 从运行进入休眠阈值 [-]，范围 [0,1)。 */
    dpc_f64_t exit_on;   /**< 从休眠恢复运行阈值 [-]，范围 (enter_off,1]。 */
    uint32_t  min_on;    /**< 运行态最少拍数 [1,1e6]。 */
    uint32_t  min_off;   /**< 休眠态最少拍数 [1,1e6]。 */
} dpc_burst_cfg_f64_t;

/** Burst 状态；gate=0 仅表示不给运行许可。 */
typedef struct
{
    dpc_f64_t enter_off; /**< 关断阈值。 */
    dpc_f64_t exit_on;   /**< 恢复阈值。 */
    uint32_t  min_on;    /**< 最少运行拍数。 */
    uint32_t  min_off;   /**< 最少停机拍数。 */
    uint32_t  dwell;     /**< 当前状态已持续拍数，饱和计数。 */
    uint32_t  gate;      /**< 当前软件门控输出 0 或 1。 */
    uint32_t  ready;     /**< 初始化成功。 */
} dpc_burst_f64_t;

/** @brief 初始化有限迟滞带和最短驻留时间；错误则清零。 */
dpc_status_t dpc_burst_init_f64(dpc_burst_f64_t *burst, const dpc_burst_cfg_f64_t *cfg);

/** @brief 用归一化载荷产生软件门控许可；0 禁止，1 允许。
 *  @param[in,out] burst 已初始化的独占状态。
 *  @param[in] load 有限、归一化 [0,1] 的负载指示量。
 *  @param[in] enable 1 启用策略，0 清零并立即请求停机。
 *  @note 只有 BSP 能确保 PWM 周期边界安全停启，软启动及硬件快断另行实现。
 */
DPC_FORCE_INLINE uint32_t dpc_burst_run_f64(dpc_burst_f64_t *burst, dpc_f64_t load, uint32_t enable)
{
    if (enable == 0u)
    {
        burst->gate  = 0u;
        burst->dwell = 0u;
        return 0u;
    }
    if (burst->gate == 0u)
    {
        if (burst->dwell < burst->min_off)
        {
            ++burst->dwell;
        }
        if ((burst->dwell >= burst->min_off) && (load >= burst->exit_on))
        {
            burst->gate  = 1u;
            burst->dwell = 0u;
        }
    }
    else
    {
        if (burst->dwell < burst->min_on)
        {
            ++burst->dwell;
        }
        if ((burst->dwell >= burst->min_on) && (load <= burst->enter_off))
        {
            burst->gate  = 0u;
            burst->dwell = 0u;
        }
    }
    return burst->gate;
}

/** @brief 复位门控与驻留计数到安全关闭态，保留已配置门限。
 *  @param[in,out] burst 独占实例。
 */
void dpc_burst_reset_f64(dpc_burst_f64_t *burst);

/** @brief 带输入与实例状态校验的安全 Burst 步进；异常立即撤回许可。
 *  @param[in,out] burst 已初始化独占实例。
 *  @param[in] load 归一化负载指示 [-]，有限且范围 [0, 1]。
 *  @param[in] enable 0 立即停机，1 允许按迟滞决策。
 *  @param[out] gate_out 门控许可 0 或 1；失败强制清零。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_STATE / DPC_ERR_RANGE。
 */
dpc_status_t dpc_burst_step_f64(dpc_burst_f64_t *burst, dpc_f64_t load, uint32_t enable, uint32_t *gate_out);

#ifdef __cplusplus
}
#endif
#endif
