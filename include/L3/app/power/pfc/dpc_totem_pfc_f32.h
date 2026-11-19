/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_totem_pfc_f32.h
 *  @brief 单相图腾柱无桥 PFC：过零状态机与桥臂安全许可。
 */
#ifndef DPC_TOTEM_PFC_F32_H
#define DPC_TOTEM_PFC_F32_H
#include "L3/app/power/pfc/dpc_boost_pfc_f32.h"
#ifdef __cplusplus
extern "C" {
#endif

/** 基础 Boost 电压/电流环与图腾柱额外换向守卫。 */
typedef struct
{
    dpc_boost_pfc_cfg_f32_t boost;            /**< 共享平均电流与电压闭环配置。 */
    dpc_f32_t               polarity_band;    /**< LF 换向的电压滞回/无效带 [V]。 */
    dpc_f32_t               reversal_current; /**< 电压远离过零时允许的反向电流 [A]。 */
    uint32_t                blank_samples;    /**< 过零/变极性后关闭高频开关的拍数 [1,1000]。 */
} dpc_totem_pfc_cfg_f32_t;

/** 由 BSP 提供带符号的单相电压和电感电流。 */
typedef struct
{
    dpc_f32_t vac;                            /**< 交流瞬时电压 [V]。 */
    dpc_f32_t vbus;                           /**< 直流母线 [V]。 */
    dpc_f32_t il_signed;                      /**< 交流侧带符号的实际电感电流 [A]。 */
    dpc_f32_t vbus_ref;                       /**< 母线电压命令 [V]。 */
    uint32_t  sample_valid;                   /**< ADC 采样有效。 */
    uint32_t  grid_valid;                     /**< BSP 已验证电网同步许可。 */
    uint32_t  interlock_ok;                   /**< LF/HF 独立硬件互锁许可。 */
    uint32_t  enable;                         /**< 应用使能 0/1。 */
} dpc_totem_pfc_in_f32_t;

/** 慢桥两种极性从不同时许可；仍必须由硬件驱动进行互锁。 */
typedef struct
{
    dpc_f32_t duty;                           /**< 高频 Boost 调制占空比 [0,duty_max]。 */
    dpc_f32_t current_ref;                    /**< 内环电流参考 [A]，绝对值。 */
    dpc_f32_t theta;                          /**< SOGI 相位诊断 [rad]。 */
    uint32_t  hf_enable;                      /**< 高频同步开关许可。 */
    uint32_t  lf_positive;                    /**< 正半周慢臂许可。 */
    uint32_t  lf_negative;                    /**< 负半周慢臂许可。 */
    uint32_t  blanking;                       /**< 过零/换向禁止 PWM 状态。 */
    uint32_t  faults;                         /**< 软件故障锁存。 */
} dpc_totem_pfc_out_f32_t;

/** 图腾柱独占状态。 */
typedef struct
{
    dpc_boost_pfc_f32_t boost;                /**< 内部整流电感电流控制核。 */
    dpc_f32_t           polarity_band;        /**< 过零安全带 [V]。 */
    dpc_f32_t           reverse_limit;        /**< 反向电流异常阈值 [A]。 */
    uint32_t            blank_samples;        /**< 连续空白拍数。 */
    uint32_t            remaining;            /**< 尚需等待的完整空白拍数。 */
    int32_t             last_sign;            /**< 上一次稳态电压极性 -1/0/1。 */
    uint32_t            ready;                /**< 初始化成功。 */
} dpc_totem_pfc_f32_t;

/** @brief 初始化共享 Boost 控制和过零无桥 LF 换向保护。 */
dpc_status_t dpc_totem_pfc_init_f32(dpc_totem_pfc_f32_t *pfc, const dpc_totem_pfc_cfg_f32_t *cfg);

/** @brief 同拍输出 HF PWM 与 LF 极性请求，换向及故障时关断所有桥臂。 */
void dpc_totem_pfc_fast_step_f32(dpc_totem_pfc_f32_t *pfc, const dpc_totem_pfc_in_f32_t *in,
                                 dpc_totem_pfc_out_f32_t *out);

/** @brief 仅在实际停机且已确认外部桥臂安全后清故障。 */
dpc_status_t dpc_totem_pfc_clear_f32(dpc_totem_pfc_f32_t *pfc);
#ifdef __cplusplus
}
#endif
#endif
