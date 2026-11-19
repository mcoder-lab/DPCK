/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_llc_f32.h
 *  @brief 半桥 LLC 谐振变换器：高频安全启动、PFM 电压环、轻载 Burst。
 */
#ifndef DPC_LLC_F32_H
#define DPC_LLC_F32_H
#include "L2/pe/modulation/dpc_pfm_f32.h"
#include "L2/pe/modulation/dpc_burst_f32.h"
#include "L2/ctrl/controller/dpc_pi_f32.h"
#include "L2/ctrl/ref/dpc_softstart_f32.h"
#include "L2/pe/protect/dpc_fault.h"
#ifdef __cplusplus
extern "C" {
#endif

/** LLC 电压误差 PI 输出所需的降频量 [Hz]。 */
typedef struct
{
    dpc_pi_cfg_f32_t    voltage;         /**< 降频修正 PI，必须输出 [0,f_max-f_min] Hz。 */
    dpc_pfm_cfg_f32_t   frequency;       /**< PFM 时基、允许范围、最高启动频率和频率限速。 */
    dpc_burst_cfg_f32_t burst;           /**< 轻载/休眠滞环。 */
    dpc_f32_t           slew;            /**< 电压命令软启动率 [V/s]。 */
    dpc_f32_t           v_in_min;        /**< 母线下限 [V]。 */
    dpc_f32_t           v_in_max;        /**< 母线上限 [V]。 */
    dpc_f32_t           v_out_min;       /**< 输出可用最低值 [V]。 */
    dpc_f32_t           v_out_trip;      /**< 二次侧过压锁存 [V]。 */
    dpc_f32_t           current_trip;    /**< 谐振电流绝对限值 [A]。 */
    dpc_f32_t           inductive_floor; /**< 保守频率下限 [Hz]，不代替容性区判定。 */
} dpc_llc_cfg_f32_t;

/** LLC 同拍外部实际测量与联锁。 */
typedef struct
{
    dpc_f32_t vin;                       /**< 一次侧母线 [V]。 */
    dpc_f32_t vout;                      /**< 二次侧输出 [V]。 */
    dpc_f32_t resonant_i;                /**< 谐振电流瞬时测量 [A]。 */
    dpc_f32_t reference;                 /**< 二次侧输出设定 [V]。 */
    dpc_f32_t load_norm;                 /**< 归一化负载 [0,1]，供 Burst 使用。 */
    uint32_t  sample_valid;              /**< ADC、调度有效为 1。 */
    uint32_t  interlock_ok;              /**< BSP 已确认外部保护许可为 1。 */
    uint32_t  enable;                    /**< 使能 0/1。 */
} dpc_llc_in_f32_t;

/** 输出给 PWM BSP 的要求，不包含实际死区/同步整流。 */
typedef struct
{
    dpc_f32_t frequency;                 /**< 互补桥臂切换频率 [Hz]。 */
    dpc_f32_t duty;                      /**< 固定 0.5，由 BSP 插入死区。 */
    dpc_f32_t ramp_ref;                  /**< 已限速电压参考 [V]。 */
    uint32_t  pwm_enable;                /**< 0 必须使所有谐振桥管停止。 */
    uint32_t  burst_on;                  /**< Burst 的门控。 */
    uint32_t  faults;                    /**< 锁存故障。 */
} dpc_llc_out_f32_t;

/** 单写者状态。 */
typedef struct
{
    dpc_pi_f32_t        voltage;         /**< 降频控制器。 */
    dpc_pfm_f32_t       frequency;       /**< 频率命令速率限幅。 */
    dpc_burst_f32_t     burst;           /**< 轻载驻留状态。 */
    dpc_softstart_f32_t start;           /**< 电压参考限速。 */
    dpc_fault_t         fault;           /**< 锁存软件故障。 */
    dpc_f32_t           v_in_min;        /**< 母线下限。 */
    dpc_f32_t           v_in_max;        /**< 母线上限。 */
    dpc_f32_t           v_out_min;       /**< 输出下限。 */
    dpc_f32_t           v_out_trip;      /**< 过压上限。 */
    dpc_f32_t           current_trip;    /**< 谐振电流上限。 */
    uint32_t            ready;           /**< 初始化完成。 */
    uint32_t            armed;           /**< 运行请求已观察。 */
} dpc_llc_f32_t;

/** @brief 初始化 PFM、PI、Burst 与谐振频率安全约束，失败清零实例。 */
dpc_status_t dpc_llc_init_f32(dpc_llc_f32_t *llc, const dpc_llc_cfg_f32_t *cfg);

/** @brief 固定时间快拍 LLC 软件控制与故障锁存，门极由 BSP 实施。 */
void dpc_llc_fast_step_f32(dpc_llc_f32_t *llc, const dpc_llc_in_f32_t *in, dpc_llc_out_f32_t *out);

/** @brief 停机确认并由外部完成故障恢复后清故障。 */
dpc_status_t dpc_llc_clear_f32(dpc_llc_f32_t *llc);
#ifdef __cplusplus
}
#endif
#endif
