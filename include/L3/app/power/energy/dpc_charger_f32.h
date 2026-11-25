/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_charger_f32.h
 *  @brief 多段电池充电器管理：Trickle→CC→CV→Float→Complete 状态机、温度电压补偿、高温降额与瓦时/安时累计。
 */
#ifndef DPC_CHARGER_F32_H
#define DPC_CHARGER_F32_H

#include "L2/pe/measure/dpc_energy_f32.h"
#include "L2/pe/protect/dpc_derate_f32.h"
#include "L2/pe/protect/dpc_fault.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 充电器状态机阶段。 */
#define DPC_CHG_STAGE_IDLE 0u
#define DPC_CHG_STAGE_TRICKLE 1u
#define DPC_CHG_STAGE_CC 2u
#define DPC_CHG_STAGE_CV 3u
#define DPC_CHG_STAGE_FLOAT 4u
#define DPC_CHG_STAGE_COMPLETE 5u
#define DPC_CHG_STAGE_FAULT 6u

/** 充电器辅助诊断告警位（不替代锁存故障）。 */
#define DPC_CHG_ALARM_DERATING UINT32_C(0x01)
#define DPC_CHG_ALARM_OVERTEMP UINT32_C(0x02)
#define DPC_CHG_ALARM_UNDERTEMP UINT32_C(0x04)
#define DPC_CHG_ALARM_TIMEOUT UINT32_C(0x08)
#define DPC_CHG_ALARM_ENERGY_SAT UINT32_C(0x10)

/** 多段电池充电器配置参数。 */
typedef struct
{
    dpc_f32_t ts;                   /**< 步进调用周期 [s]，范围 [1e-6, 0.1]。 */
    dpc_f32_t v_min_detect;         /**< 电池反接/短路欠压门限 [V]，≥ 0。 */
    dpc_f32_t v_precharge;          /**< 涓流转恒流电压门限 [V]，> v_min_detect。 */
    dpc_f32_t v_cv;                 /**< 额定温度下恒压吸收目标 [V]，> v_precharge。 */
    dpc_f32_t v_float;              /**< 浮充维持电压 [V]（0 表示 CV 结束后直接 Complete）。 */
    dpc_f32_t v_recharge;           /**< 充满/浮充后复充电压门限 [V]，< v_cv。 */
    dpc_f32_t v_cv_enter_tol;       /**< CC 转 CV 电压提前量 [V]，≥ 0。 */
    dpc_f32_t v_trip;               /**< 电池过压跳闸门限 [V]，> v_cv。 */
    dpc_f32_t i_trickle;            /**< 涓流预充电流目标 [A]，> 0。 */
    dpc_f32_t i_cc;                 /**< 恒流阶段最大电流 [A]，≥ i_trickle。 */
    dpc_f32_t i_term;               /**< CV 阶段截止尾电流 [A]，范围 (0, i_cc)。 */
    dpc_f32_t i_float;              /**< 浮充阶段限流 [A]（v_float > 0 时 > 0）。 */
    dpc_f32_t i_trip;               /**< 充电过流跳闸门限 [A]，> i_cc。 */
    dpc_f32_t temp_ref_c;           /**< 电压温度补偿基准温度 [°C]（典型 25 °C）。 */
    dpc_f32_t temp_comp_v_c;        /**< 电池电压温度补偿斜率 [V/°C]（典型 ≤ 0）。 */
    dpc_f32_t temp_min_c;           /**< 低温禁止充电保护门限 [°C]。 */
    dpc_f32_t temp_max_c;           /**< 高温保护关断门限 [°C]，> derate_end_c。 */
    dpc_f32_t derate_start_c;       /**< 高温降额起始温度 [°C]，> temp_min_c。 */
    dpc_f32_t derate_end_c;         /**< 高温降额终点温度 [°C]，> derate_start_c。 */
    dpc_f32_t derate_min;           /**< 最高温降额剩余比例 [-]，范围 [0, 1]。 */
    dpc_f32_t max_trickle_s;        /**< 涓流阶段最长超时 [s]（0 表示不限）。 */
    dpc_f32_t max_charge_s;         /**< 总充电最长超时 [s]（0 表示不限）。 */
    uint32_t  term_confirm;         /**< CV 尾电流截止连续确认拍数 [1, 100000]。 */
} dpc_charger_cfg_f32_t;

/** 多段电池充电器单拍采样输入。 */
typedef struct
{
    dpc_f32_t v_bat;                /**< 电池实测端电压 [V]。 */
    dpc_f32_t i_bat;                /**< 电池实测充电电流 [A]（正为充入）。 */
    dpc_f32_t temp_c;               /**< 电池/功率级温度 [°C]。 */
    uint32_t  sample_valid;         /**< ADC 采样有效为 1。 */
    uint32_t  interlock_ok;         /**< BMS/硬件互锁允许充电为 1。 */
    uint32_t  enable;               /**< 软件充电使能 0 或 1。 */
} dpc_charger_in_f32_t;

/** 多段电池充电器参考指令、计量与状态输出。 */
typedef struct
{
    dpc_f32_t v_ref;                /**< 给下游功率级的电压目标 [V]（已做温度补偿）。 */
    dpc_f32_t i_ref;                /**< 给下游功率级的电流上限 [A]（已做高温降额）。 */
    dpc_f32_t derate_factor;        /**< 当前热降额系数 [-]，范围 [0, 1]。 */
    dpc_f32_t energy_wh;            /**< 本次充电累计充入能量 [Wh]。 */
    dpc_f32_t charge_ah;            /**< 本次充电累计充入电量 [Ah]。 */
    dpc_f32_t elapsed_s;            /**< 本次充电累计有效时间 [s]。 */
    uint32_t  stage;                /**< DPC_CHG_STAGE_*。 */
    uint32_t  power_enable;         /**< 请求下游功率级运行（1）或停机（0）。 */
    uint32_t  alarm_flags;          /**< DPC_CHG_ALARM_* 位掩码。 */
    uint32_t  faults;               /**< 锁存故障位掩码。 */
} dpc_charger_out_f32_t;

/** 多段电池充电器运行实例（单写者，零动态分配）。 */
typedef struct
{
    dpc_energy_f32_t energy;        /**< 能量累计器（Kahan Wh）。 */
    dpc_derate_f32_t derate;        /**< 高温降额器。 */
    dpc_fault_t      fault;         /**< 故障锁存。 */
    dpc_f32_t        ts;            /**< 步进周期 [s]。 */
    dpc_f32_t        v_min;         /**< 最低检测电压 [V]。 */
    dpc_f32_t        v_pre;         /**< 预充门限 [V]。 */
    dpc_f32_t        v_cv;          /**< 额定 CV 电压 [V]。 */
    dpc_f32_t        v_float;       /**< 额定浮充电压 [V]。 */
    dpc_f32_t        v_rechg;       /**< 复充门限 [V]。 */
    dpc_f32_t        v_cv_tol;      /**< CC→CV 提前量 [V]。 */
    dpc_f32_t        v_trip;        /**< 过压门限 [V]。 */
    dpc_f32_t        i_trickle;     /**< 涓流电流 [A]。 */
    dpc_f32_t        i_cc;          /**< 恒流电流 [A]。 */
    dpc_f32_t        i_term;        /**< 截止尾电流 [A]。 */
    dpc_f32_t        i_float;       /**< 浮充限流 [A]。 */
    dpc_f32_t        i_trip;        /**< 过流门限 [A]。 */
    dpc_f32_t        t_ref_c;       /**< 温补基准温度 [°C]。 */
    dpc_f32_t        t_comp;        /**< 电压温补斜率 [V/°C]。 */
    dpc_f32_t        t_min_c;       /**< 低温跳闸 [°C]。 */
    dpc_f32_t        t_max_c;       /**< 高温跳闸 [°C]。 */
    dpc_f32_t        max_trk_s;     /**< 涓流超时 [s]。 */
    dpc_f32_t        max_chg_s;     /**< 总充电超时 [s]。 */
    dpc_f32_t        ah_sum;        /**< 安时累计主和 [A·s]。 */
    dpc_f32_t        ah_comp;       /**< 安时 Kahan 补偿 [A·s]。 */
    dpc_f32_t        trk_s;         /**< 涓流阶段已用时间 [s]（由 64 位节拍换算）。 */
    dpc_f32_t        elapsed_s;     /**< 本次充电总时间 [s]（由 64 位节拍换算）。 */
    uint64_t         trk_ticks;     /**< 涓流阶段已用整数节拍数（防止长时 f32 累加停滞）。 */
    uint64_t         elapsed_ticks; /**< 本次充电总整数节拍数。 */
    uint64_t         max_trk_ticks; /**< 涓流超时节拍阈值（0 表示不限）。 */
    uint64_t         max_chg_ticks; /**< 总充电超时节拍阈值（0 表示不限）。 */
    uint32_t         term_req;      /**< 尾电流连续确认拍数。 */
    uint32_t         term_cnt;      /**< 当前尾电流连续计数。 */
    uint32_t         stage;         /**< 当前阶段。 */
    uint32_t         alarms;        /**< 锁存辅助告警位。 */
    uint32_t         ready;         /**< 初始化就绪。 */
    uint32_t         armed;         /**< 上拍使能状态。 */
} dpc_charger_f32_t;

/** @brief 初始化多段电池充电器；参数非法时清零实例。 */
dpc_status_t dpc_charger_init_f32(dpc_charger_f32_t *chg, const dpc_charger_cfg_f32_t *cfg);

/** @brief 单拍执行充电阶段状态机、温补与热降额、能量/电量累计及安全保护。
 *  @note 锂电单体均衡、硬件 BMS 过充/过温继电器切断必须由独立硬件保护电路保障。
 */
void dpc_charger_fast_step_f32(dpc_charger_f32_t *chg, const dpc_charger_in_f32_t *in, dpc_charger_out_f32_t *out);

/** @brief 确认停机（enable=0）后清除故障锁存并复位充电计时与累计器。 */
dpc_status_t dpc_charger_clear_f32(dpc_charger_f32_t *chg);

#ifdef __cplusplus
}
#endif
#endif
