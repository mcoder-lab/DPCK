/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_svpwm_q15.h
 *  @brief Q15 定点三相两电平 SVPWM（极值零序注入，零 FPU 依赖）。
 *  @details 输入为按直流母线电压归一化的 α-β 电压指令（Q15，满幅 ±1.0 对应 ±Vbus），
 *           输出三相占空比 Q15 [0, 32767] 对应 [0, ~1.0)。
 */
#ifndef DPC_SVPWM_Q15_H
#define DPC_SVPWM_Q15_H

#include "L1/math/dpc_qmath.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Q15 SVPWM 三相占空比输出。 */
typedef struct
{
    dpc_q15_t da;        /**< A 相占空比 Q15，范围 [0, 32767]。 */
    dpc_q15_t db;        /**< B 相占空比 Q15，范围 [0, 32767]。 */
    dpc_q15_t dc;        /**< C 相占空比 Q15，范围 [0, 32767]。 */
    uint16_t  saturated; /**< 发生六边形/占空比限幅时为 1，否则 0。 */
} dpc_svpwm_out_q15_t;

/** @brief 执行一拍 Q15 极值零序注入 SVPWM（零浮点、零除法）。
 *  @param[in] ab 归一化 α-β 电压指令（以 Vbus 为基准），非空。
 *  @param[out] out 三相占空比与饱和标记，非空。
 *  @return DPC_OK / DPC_ERR_PARAM。
 */
dpc_status_t dpc_svpwm_step_q15(const dpc_ab_q15_t *ab, dpc_svpwm_out_q15_t *out);

#ifdef __cplusplus
}
#endif
#endif
