/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file    board_buck_cvcc_hal.h
 * @brief   F28377S 三相交错可编程 CV/CC 同步 Buck 标杆工程板级抽象接口与顶层状态编码。
 */
#ifndef DPC_BOARD_BUCK_CVCC_HAL_H
#define DPC_BOARD_BUCK_CVCC_HAL_H

#include "board_buck_cvcc_cfg.h"
#include "buck_cvcc_cla_shared.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 顶层电源安全管理状态机（MOD_FSM）状态编号。 */
#define DPC_PSU_SYS_BOOT_CAL  UINT16_C(0) /**< 上电禁波 1024 点电流传感器静止零偏自校准态。 */
#define DPC_PSU_SYS_STANDBY   UINT16_C(1) /**< 母线就绪安全待机态（ePWM 保持 OST 硬锁低）。 */
#define DPC_PSU_SYS_RUN       UINT16_C(2) /**< 功率级 50 kHz 闭环运行态（含 1800 W 恒功率包络折算）。 */
#define DPC_PSU_SYS_DISCHARGE UINT16_C(3) /**< 正常停机受控主动泄放与外接电池防反灌监测态。 */
#define DPC_PSU_SYS_FAULT     UINT16_C(4) /**< 故障锁存封波安全态（需停机确认后显式清除）。 */
#define DPC_PSU_SYS_COUNT     UINT16_C(5) /**< 顶层状态总数。 */

/** 顶层电源状态机输入事件编码。 */
#define DPC_PSU_EVT_NONE       UINT16_C(0) /**< 无状态转移事件。 */
#define DPC_PSU_EVT_CAL_OK     UINT16_C(1) /**< 上电零偏采样满帧且通过物理窗口校验。 */
#define DPC_PSU_EVT_START_REQ  UINT16_C(2) /**< 母线就绪且收到启动指令。 */
#define DPC_PSU_EVT_STOP_REQ   UINT16_C(3) /**< 收到正常停机指令。 */
#define DPC_PSU_EVT_BLEED_DONE UINT16_C(4) /**< 输出残压降至安全门限或触发外接源防反灌保护退出泄放。 */
#define DPC_PSU_EVT_FAULT      UINT16_C(5) /**< 快环或慢环检测到异常跳闸（强制进入 FAULT 态）。 */
#define DPC_PSU_EVT_CLEAR_OK   UINT16_C(6) /**< 停机确认后 CLA 与硬件保护锁存均已清除完毕。 */

/** 顶层电源用户设定指令结构（可在调试器 Expressions 窗口或通信层在线修改）。 */
typedef struct
{
    uint32_t  run_cmd;       /**< 用户启停请求：0 = 停机，1 = 启动输出。 */
    uint32_t  clear_fault;   /**< 停机态写 1 请求清除锁存故障（消费后自动归零）。 */
    uint32_t  mode;          /**< 主调节模式：0 = DPC_BUCK_CVCC_MODE_CV，1 = CC。 */
    dpc_f32_t v_set_v;       /**< 目标输出电压或 CC 模式限压上限 [V]。 */
    dpc_f32_t i_set_a;       /**< 目标输出电流或 CV 模式限流上限 [A]。 */
    dpc_f32_t p_limit_w;     /**< 恒功率包络上限 [W]（自动将有效限流折算为 min(i_set, P/v_set)）。 */
    uint32_t  usr_ovp_en;    /**< 用户可编程 OVP 使能 0/1。 */
    dpc_f32_t usr_ovp_v;     /**< 用户可编程 OVP 跳闸门限 [V]。 */
    uint32_t  usr_ocp_en;    /**< 用户可编程 OCP 使能 0/1。 */
    dpc_f32_t usr_ocp_a;     /**< 用户可编程 OCP 跳闸门限 [A]。 */
    uint32_t  usr_opp_en;    /**< 用户可编程 OPP 使能 0/1。 */
    dpc_f32_t usr_opp_w;     /**< 用户可编程 OPP 跳闸门限 [W]。 */
} dpc_psu_user_cmd_t;

/** @brief 初始化 F28377S 真实外设（时钟/GPIO/CMPSS/ADC/CLA1/ePWM）或主机端三相 RL+C 仿真对象。 */
dpc_status_t dpc_psu_hal_init(void);

/** @brief 推进一拍后台硬件轮询（实板为空操作，主机仿真推进一拍 20 us 50 kHz 功率级与快环）。 */
void dpc_psu_hal_poll_fast_bg(void);

/** @brief 轮询 1 kHz (1.000 ms) 慢环管理节拍（到期返回 1 并自动喂狗，未到期返回 0）。 */
uint32_t dpc_psu_hal_poll_1ms_tick(void);

/** @brief 控制外部 PWM 缓冲器硬件门控使能脚（仅在 DPC_PSU_ENABLE_POWER_STAGE != 0 时允许置高）。 */
void dpc_psu_hal_set_driver_enable(uint32_t enable);

/** @brief 设置受控主动泄放辅助 PWM 占空比（duty <= 0 时强制关断泄放管）。 */
void dpc_psu_hal_set_bleeder_duty(dpc_f32_t duty);

/** @brief 查询硬件级 TripZone OST 或片内 CMPSS 数字滤波比较器是否发生锁存跳闸。 */
uint32_t dpc_psu_hal_hw_trip_latched(void);

/** @brief 立即切断外部缓冲器门控、强制三相 ePWM OST 封波并关闭主动泄放管。 */
void dpc_psu_hal_force_safe_off(void);

/** @brief 在确认停机安全后清除片内 CMPSS 锁存与 ePWM TZOST 源事件标志。 */
void dpc_psu_hal_clear_hw_trips(void);

#if DPC_BOARD_USE_SIM_PLANT
/** @brief 主机闭环仿真专用：配置输入母线电压、负载电阻与初始输出电容预偏置残压（负值保持当前电压）。 */
void dpc_psu_sim_set_plant(dpc_f32_t v_bus_v, dpc_f32_t r_load_ohm, dpc_f32_t prebias_vout_v);
#endif

#ifdef __cplusplus
}
#endif

#endif /* DPC_BOARD_BUCK_CVCC_HAL_H */
