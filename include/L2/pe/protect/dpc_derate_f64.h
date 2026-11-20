/* SPDX-License-Identifier: Apache-2.0 */
/* 本文件由 tools/codegen/gen_precision.py 生成，源文件 dpc_derate_f32.h。 */
/** @file dpc_derate_f64.h
 *  @brief 温度升高时的单调功率削减系数，异常输入强制为零。
 */
#ifndef DPC_DERATE_F64_H
#define DPC_DERATE_F64_H
#include "L0/core/dpc_types.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct
{
    dpc_f64_t start_c; /**< 开始降额温度 [°C]。 */
    dpc_f64_t end_c;   /**< 最低功率温度 [°C]。 */
    dpc_f64_t minimum; /**< 高温最小许可系数 [0,1]。 */
    dpc_f64_t slope;   /**< 温度变化斜率 [1/°C]。 */
} dpc_derate_f64_t;

/** @brief 预计算温度降额斜率。
 *  @param[out] derate 失败归零。
 *  @param[in] start_c 有限温度 [-100,200] °C。
 *  @param[in] end_c 有限结束温度，大于 start_c 且 ≤250 °C。
 *  @param[in] minimum 降额最小系数 [0,1]。
 *  @return DPC_OK / DPC_ERR_PARAM / DPC_ERR_RANGE。
 */
dpc_status_t dpc_derate_init_f64(dpc_derate_f64_t *derate, dpc_f64_t start_c,
                                  dpc_f64_t end_c, dpc_f64_t minimum);

/** @brief 输入温度得到瞬时软件许可比例。
 *  @param[in] derate 已初始化实例。
 *  @param[in] temp_c 传感器温度 [°C]，非有限直接返回安全零。
 *  @return [minimum,1]，非有限输入返回 0。
 *  @note 常数时间、无需除法，应用负责输出斜率和执行器互锁。
 */
dpc_f64_t dpc_derate_run_f64(const dpc_derate_f64_t *derate, dpc_f64_t temp_c);
#ifdef __cplusplus
}
#endif
#endif
