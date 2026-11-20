/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_ntc_f32.h。 */
/** @file dpc_ntc_f64.h
 *  @brief 单调五节点 NTC 分压标定查表，断路和短路检测。
 */
#ifndef DPC_NTC_F64_H
#define DPC_NTC_F64_H
#include "L0/core/dpc_types.h"
#ifdef __cplusplus
extern "C" {
#endif
#define DPC_NTC_POINTS 5u
typedef struct
{
    dpc_f64_t ratio[DPC_NTC_POINTS]; /**< 标定电压/Vref 比值，严格递增。 */
    dpc_f64_t temp_c[DPC_NTC_POINTS];/**< 比值对应温度 [°C]，严格递减。 */
} dpc_ntc_cfg_f64_t;
typedef struct
{
    dpc_ntc_cfg_f64_t cfg;           /**< 标定点快照。 */
    dpc_f64_t inv_span[DPC_NTC_POINTS-1u];/**< 相邻电压比之差倒数。 */
} dpc_ntc_f64_t;

/** @brief 校验严格单调 NTC 查表并预计算倒数。
 *  @param[out] ntc 独占实例，失败清零。
 *  @param[in] cfg 电压比例位于 (0,1)，对应温度 [-100,250] °C。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_ntc_init_f64(dpc_ntc_f64_t *ntc, const dpc_ntc_cfg_f64_t *cfg);

/** @brief 线性插值 NTC 温度；开路/短路/超表输入拒绝，输出归零。
 *  @param[in] ntc 已配置实例。
 *  @param[in] ratio 有限分压比，位于首末标定点之间。
 *  @param[out] temp_c 计算温度 [°C]，失败归零。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 *  @note 固定至多 4 次比较、无动态计算三角/对数。
 */
dpc_status_t dpc_ntc_run_f64(const dpc_ntc_f64_t *ntc, dpc_f64_t ratio, dpc_f64_t *temp_c);
#ifdef __cplusplus
}
#endif
#endif
