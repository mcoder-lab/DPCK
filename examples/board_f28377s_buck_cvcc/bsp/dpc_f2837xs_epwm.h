/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file    dpc_f2837xs_epwm.h
 * @brief   TI TMS320F2837xS 多相交错锁相零毛刺 ePWM、波谷 ADC 触发与异步 OST 硬封波参考驱动（兼容 CPU/CLA1）。
 */
#ifndef DPC_F2837XS_EPWM_H
#define DPC_F2837XS_EPWM_H

#include "L0/core/dpc_types.h"
#include "L1/math/dpc_basic_f32.h"
#include "dpc_f2837xs_regs.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 无毛刺 PWM 三态安全解封状态机编码（兼容 CPU 快环与 CLA1 任务）。 */
#define DPC_F2837XS_PWM_STOPPED UINT32_C(0)
#define DPC_F2837XS_PWM_PRIMED  UINT32_C(1)
#define DPC_F2837XS_PWM_RUNNING UINT32_C(2)

/** 单相互补功率半桥 ePWM 静态配置描述符。 */
typedef struct
{
    uint32_t base;             /**< ePWM 外设基址（如 DPC_F2837XS_EPWM2_BASE）。 */
    uint16_t tbprd;            /**< 增减计数半周期计数（f_sw = EPWMCLK / (2 * tbprd)）。 */
    uint16_t phase_ticks;      /**< 相对同步脉冲的载波相移计数值。 */
    uint16_t count_up_on_sync; /**< 同步时刻计数方向：1=向上计数，0=向下计数。 */
    uint16_t deadtime_ticks;   /**< 互补上下管上升/下降沿死区计数值（每拍 10 ns @ 100MHz）。 */
} dpc_f2837xs_epwm_phase_cfg_t;

#if !DPC_TARGET_CLA
/** @brief 配置内部同步主时基或同步脉冲透传桥（不驱动外部功率引脚）。 */
void dpc_f2837xs_epwm_cfg_sync_bridge(uint32_t base, uint16_t tbprd, uint16_t is_root_master);

/** @brief 配置 EPWM4/EPWM7 同步链路统一取自 EPWM1SYNCOUT。 */
void dpc_f2837xs_epwm_route_sync_from_epwm1(void);

/** @brief 配置单相功率半桥：冻结预装活动周期、波谷静默对称调制、互补死区与异步 DCAEVT1/TZ1 硬封波。 */
void dpc_f2837xs_epwm_cfg_half_bridge(const dpc_f2837xs_epwm_phase_cfg_t *cfg);

/** @brief 配置独立单端辅助 PWM（如受控主动泄放通道，初始化默认强制低电平关断）。 */
void dpc_f2837xs_epwm_cfg_aux_single(uint32_t base, uint16_t tbprd);

/** @brief 更新单端辅助 PWM 占空比（duty <= 0.001 时自动恢复连续软件强制低电平）。 */
void dpc_f2837xs_epwm_set_aux_duty(uint32_t base, uint16_t tbprd, dpc_f2837xs_epwm_phase_cfg_t const *unused_cfg,
                                   dpc_f32_t duty, dpc_f32_t max_duty);

/** @brief 统一开启 TBCLKSYNC，预热 5 个载波周期完成首轮相位装载后开放各功率相波谷 SOCA 触发。 */
void dpc_f2837xs_epwm_start_timebase_and_soca(const uint32_t *phase_bases, uint16_t phase_count, uint32_t warmup_us);

/** @brief 检查指定功率相数组中是否存在任一 OST 或 DCAEVT1 硬件封波锁存。 */
uint16_t dpc_f2837xs_epwm_any_tripped(const uint32_t *phase_bases, uint16_t phase_count);

/** @brief 立即对指定功率相数组施加软件 OST 强制单次封波（上下管同时强制低电平高阻）。 */
void dpc_f2837xs_epwm_force_ost_all(const uint32_t *phase_bases, uint16_t phase_count);

/** @brief 在确认停机安全后清除 TZOST 源事件标志（保留总 OST 锁存由快环预装比较值后再释放）。 */
void dpc_f2837xs_epwm_clear_trip_sources(const uint32_t *phase_bases, uint16_t phase_count);
#endif

/**
 * @brief 将归一化占空比映射为波谷静默对称调制 CMPA 值（规避 C2000 CMPA==0 满占空比毛刺陷阱，支持 CLA1）。
 * @param[in] duty     目标占空比 [-]。
 * @param[in] duty_max 最大允许占空比上限 [-]。
 * @param[in] tbprd    增减计数半周期 TBPRD。
 * @return 写入 CMPA 高 16 位的比较值：0 占空比返回 TBPRD+1 全周期清低，否则返回 TBPRD-ticks。
 */
DPC_FORCE_INLINE uint16_t dpc_f2837xs_epwm_duty_to_cmpa(dpc_f32_t duty, dpc_f32_t duty_max, uint16_t tbprd)
{
    const dpc_f32_t bounded = dpc_clamp_f32(duty, 0.0f, duty_max);
    const uint16_t  ticks   = (uint16_t)(bounded * (dpc_f32_t)tbprd + 0.5f);
    return (ticks == 0u) ? (tbprd + UINT16_C(1)) : (tbprd - ticks);
}

/** @brief 读取三相 ePWM 的 TZOSTFLG 硬件保护触发源掩码（支持 CLA1 快环直接调用）。 */
DPC_FORCE_INLINE uint16_t dpc_f2837xs_epwm_ost_pending_3ph(uint32_t b0, uint32_t b1, uint32_t b2)
{
    const uint16_t flags = DPC_HWREGH(b0 + DPC_F2837XS_EPWM_TZOSTFLG_O) |
                           DPC_HWREGH(b1 + DPC_F2837XS_EPWM_TZOSTFLG_O) |
                           DPC_HWREGH(b2 + DPC_F2837XS_EPWM_TZOSTFLG_O);
    return flags & DPC_F2837XS_EPWM_TZOST_SOURCES;
}

#ifdef __cplusplus
}
#endif

#endif /* DPC_F2837XS_EPWM_H */
