/* SPDX-License-Identifier: Apache-2.0 */
/**
 * @file    board_buck_cvcc_cfg.h
 * @brief   F28377S 三相 120 度交错并联可编程 CV/CC 同步 Buck 标杆工程硬件参数与安全边界配置。
 */
#ifndef DPC_BOARD_BUCK_CVCC_CFG_H
#define DPC_BOARD_BUCK_CVCC_CFG_H

#include "L0/core/dpc_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ==================== 编译期运行模式与硬件安全联锁开关 ==================== */
#ifndef DPC_BOARD_USE_SIM_PLANT
#if defined(__TMS320C28XX__)
#define DPC_BOARD_USE_SIM_PLANT 0u
#else
#define DPC_BOARD_USE_SIM_PLANT 1u
#endif
#endif

/** 0 = 安全禁波时序与零偏自检模式（可在裸 LAUNCHXL-F28377S 核心板直接运行测 CLA 50kHz WCET）；
 *  1 = 允许功率级闭环发波（仅在确认驱动板、传感器极性与硬件过流保护完好后显式开启）。
 */
#ifndef DPC_PSU_ENABLE_POWER_STAGE
#if DPC_BOARD_USE_SIM_PLANT
#define DPC_PSU_ENABLE_POWER_STAGE 1u
#else
#define DPC_PSU_ENABLE_POWER_STAGE 0u
#endif
#endif

/** 正常停机时是否启用辅助 PWM 受控输出泄放（实板确认泄放电阻功率余量后置 1，主机仿真默认开启）。 */
#ifndef DPC_PSU_ENABLE_ACTIVE_BLEEDER
#if DPC_BOARD_USE_SIM_PLANT
#define DPC_PSU_ENABLE_ACTIVE_BLEEDER 1u
#else
#define DPC_PSU_ENABLE_ACTIVE_BLEEDER 0u
#endif
#endif

/** 是否将片内 CMPSS 模拟比较器路由至 ePWM TRIP4 异步 OST 硬封波。 */
#ifndef DPC_PSU_ENABLE_CMPSS_OST
#define DPC_PSU_ENABLE_CMPSS_OST 1u
#endif

/** 外部无源/有源晶振频率 [Hz]（工业控制板常用 20 MHz，TI LaunchPad 可设为 10000000）。 */
#ifndef DPC_PSU_XTAL_HZ
#define DPC_PSU_XTAL_HZ UINT32_C(20000000)
#endif

/* ==================== 时钟与三相交错 50 kHz PWM 调制参数 ==================== */
#define DPC_PSU_PWM_FREQ_HZ          UINT32_C(50000) /* 单相开关频率 50 kHz（三相汇流等效纹波 150 kHz） */
#define DPC_PSU_CTRL_TS_SEC          (2.0e-5f)       /* 20.0 us 快环控制周期 */
#define DPC_PSU_EPWM_TBPRD           UINT16_C(1000)  /* 100 MHz / (2 * 50 kHz) = 1000 */
#define DPC_PSU_EPWM_PHASE_120_TICKS UINT16_C(667)   /* 120 度 / 240 度载波相移计数值 */
#define DPC_PSU_EPWM_DEADTIME_TICKS  UINT16_C(20)    /* 200 ns 上下管互补死区（20 * 10 ns） */
#define DPC_PSU_PWM_DUTY_MAX         (0.965f)        /* 预留高侧自举电容最低下管导通时间 */

#define DPC_PSU_BLEEDER_TBPRD        UINT16_C(2500)  /* 20 kHz 受控泄放辅助 PWM 半周期计数 */
#define DPC_PSU_BLEEDER_DUTY_ACTIVE  (0.08f)         /* 停机泄放温和导通占空比 */
#define DPC_PSU_BLEEDER_DUTY_MAX     (0.25f)         /* 泄放占空比硬上限 */

/* ==================== 可配置 GPIO 与 ADC 通道映射 ==================== */
#define DPC_PSU_PIN_EPWM_PH1_A  UINT16_C(2)  /* EPWM2A：相 1 上管 */
#define DPC_PSU_PIN_EPWM_PH1_B  UINT16_C(3)  /* EPWM2B：相 1 下管 */
#define DPC_PSU_PIN_EPWM_BLEED  UINT16_C(4)  /* EPWM3A：受控主动泄放管 */
#define DPC_PSU_PIN_EPWM_PH2_A  UINT16_C(10) /* EPWM6A：相 2 上管 */
#define DPC_PSU_PIN_EPWM_PH2_B  UINT16_C(11) /* EPWM6B：相 2 下管 */
#define DPC_PSU_PIN_EPWM_PH3_A  UINT16_C(12) /* EPWM7A：相 3 上管 */
#define DPC_PSU_PIN_EPWM_PH3_B  UINT16_C(13) /* EPWM7B：相 3 下管 */
#define DPC_PSU_PIN_TZ1_EXT     UINT16_C(62) /* Input X-BAR INPUT1：低有效外部硬件封波联锁输入 */
#define DPC_PSU_PIN_PWM_BUF_OE  UINT16_C(87) /* 外部 PWM 驱动缓冲器高有效输出使能门控 */

#define DPC_PSU_ADCA_CH_VOUT_DIFF UINT16_C(4)  /* ADCA 16-bit 差分通道对 4/5：远端输出电压 */
#define DPC_PSU_ADCA_CH_IOUT_DIFF UINT16_C(2)  /* ADCA 16-bit 差分通道对 2/3：总输出电流 */
#define DPC_PSU_ADCB_CH_IPH1      UINT16_C(0)  /* ADCB 12-bit 单端通道 0：相 1 电感电流 */
#define DPC_PSU_ADCB_CH_IPH2      UINT16_C(1)  /* ADCB 12-bit 单端通道 1：相 2 电感电流 */
#define DPC_PSU_ADCB_CH_IPH3      UINT16_C(2)  /* ADCB 12-bit 单端通道 2：相 3 电感电流 */
#define DPC_PSU_ADCB_CH_VBUS      UINT16_C(15) /* ADCB 12-bit 单端通道 15：输入直流母线电压 */

#define DPC_PSU_ADCA_ACQPS_16B UINT16_C(79) /* 400 ns 16-bit 差分采样保持窗口（> 320 ns 手册下限） */
#define DPC_PSU_ADCB_ACQPS_12B UINT16_C(39) /* 200 ns 12-bit 单端采样保持窗口（> 75 ns 手册下限） */

/* ==================== 传感器标定系数与上电零偏合理性窗口 ==================== */
#define DPC_PSU_CAL_VBUS_ZERO_DEF  (0.0f)
#define DPC_PSU_CAL_VBUS_GAIN_DEF  (0.0147575f) /* 12-bit 单端母线分压换算增益 [V/LSB] */

#define DPC_PSU_CAL_IPH_ZERO_NOM   (2048.0f)    /* 12-bit 双向电流传感器名义中点 [LSB] */
#define DPC_PSU_CAL_IPH_ZERO_MIN   (1800.0f)    /* 上电零偏合理性下限 [LSB] */
#define DPC_PSU_CAL_IPH_ZERO_MAX   (2450.0f)    /* 上电零偏合理性上限 [LSB] */
#define DPC_PSU_CAL_IPH_GAIN_DEF   (0.0277462f) /* 分相电感电流换算增益 [A/LSB] */

#define DPC_PSU_CAL_IOUT_ZERO_NOM  (32768.0f)   /* 16-bit 差分总电流传感器名义零点 [LSB] */
#define DPC_PSU_CAL_IOUT_ZERO_MIN  (28500.0f)   /* 上电零偏合理性下限 [LSB] */
#define DPC_PSU_CAL_IOUT_ZERO_MAX  (37000.0f)   /* 上电零偏合理性上限 [LSB] */
#define DPC_PSU_CAL_IOUT_GAIN_DEF  (0.0045776f) /* 总输出电流换算增益 [A/LSB] */

#define DPC_PSU_CAL_VOUT_ZERO_DEF  (32768.0f)   /* 16-bit 差分远端输出电压零点 [LSB] */
#define DPC_PSU_CAL_VOUT_GAIN_DEF  (0.0019250f) /* 远端输出电压换算增益 [V/LSB] */

#define DPC_PSU_CMPSS1_IOUT_DAC_HI UINT16_C(3920) /* CMPSS1 总输出极限过流模拟比较阈值 */
#define DPC_PSU_CMPSS2_VOUT_DAC_HI UINT16_C(3900) /* CMPSS2 输出端极限过压模拟比较阈值 */
#define DPC_PSU_CMPSS3_IPH3_DAC_HI UINT16_C(3750) /* CMPSS3 分相电感极限过流模拟比较阈值 */

/* ==================== 额定功率包络与绝对安全保护红线 ==================== */
#define DPC_PSU_RATED_VOUT_MAX_V     (48.0f)       /* 额定最高设定电压 [V] */
#define DPC_PSU_RATED_IOUT_MAX_A     (40.0f)       /* 额定最高设定总电流 [A] */
#define DPC_PSU_RATED_POWER_MAX_W    (1800.0f)     /* 恒功率包络上限 [W] */

#define DPC_PSU_ABS_VIN_MIN_V        (48.0f)       /* 运行态母线欠压跳闸门限 [V] */
#define DPC_PSU_ABS_VIN_READY_MIN_V  (52.0f)       /* 允许并入运行态的母线最低就绪电压 [V] */
#define DPC_PSU_ABS_VIN_MAX_V        (60.0f)       /* 输入母线过压跳闸门限 [V] */
#define DPC_PSU_ABS_VOUT_TRIP_V      (59.0f)       /* 输出极限过压跳闸门限 [V] */
#define DPC_PSU_ABS_IOUT_TRIP_A      (50.0f)       /* 总输出极限过流跳闸门限 [A] */
#define DPC_PSU_ABS_IPHASE_TRIP_A    (46.5f)       /* 单相正向极限过流跳闸门限 [A] */
#define DPC_PSU_ABS_IREVERSE_TRIP_A  (5.0f)        /* 单相反向倒灌电流跳闸门限 [A] */
#define DPC_PSU_ABS_POUT_TRIP_W      (1950.0f)     /* 瞬时极限过功率门限 [W]（连续 10 拍 = 200 us） */
#define DPC_PSU_ABS_IMBALANCE_DIFF_A (12.0f)       /* 三相电感电流最大允许不均流差值 [A] */
#define DPC_PSU_ABS_IMBALANCE_TICKS  UINT32_C(250) /* 不均流持续消抖拍数（5.0 ms @ 50 kHz） */

/* ==================== 50 kHz 闭环控制器与时序默认参数 ==================== */
#define DPC_PSU_DEFAULT_V_REF_V      (24.0f)   /* 默认输出目标电压 [V] */
#define DPC_PSU_DEFAULT_I_LIMIT_A    (30.0f)   /* 默认限流上限 [A] */
#define DPC_PSU_DEFAULT_V_SLEW_VPS   (1000.0f) /* 调压斜率 1.0 V/ms */
#define DPC_PSU_DEFAULT_I_SLEW_APS   (2500.0f) /* 调流斜率 2.5 A/ms */
#define DPC_PSU_STARTUP_MIN_SEC      (0.020f)  /* 三次 S 曲线软启动归一化持续时间 [s] */

#define DPC_PSU_DEFAULT_KP_V         (5.0f)    /* 恒压外环 Kp [A/V] */
#define DPC_PSU_DEFAULT_KI_V         (6000.0f) /* 恒压外环 Ki [A/(V*s)] */
#define DPC_PSU_DEFAULT_IOUTER_MAX_A (45.0f)   /* 外环总电流指令上限 [A] */

#define DPC_PSU_DEFAULT_KP_I         (0.80f)   /* 恒流外环 Kp [A/A] */
#define DPC_PSU_DEFAULT_KI_I         (4000.0f) /* 恒流外环 Ki [A/(A*s)] */

#define DPC_PSU_DEFAULT_KP_PH        (0.022f)  /* 分相电感电流内环 Kp [1/A] */
#define DPC_PSU_DEFAULT_KI_PH        (55.0f)   /* 分相电感电流内环 Ki [1/(A*s)] */

#define DPC_PSU_CVCC_V_BAND_V        (0.050f)     /* 限压优先迟滞检测带宽 [V] */
#define DPC_PSU_CVCC_I_BAND_A        (0.050f)     /* 限流优先迟滞检测带宽 [A] */
#define DPC_PSU_CVCC_RELEASE_DELTA_A (0.010f)     /* 退出副环接管电流回差 [A] */
#define DPC_PSU_CVCC_ENTER_TICKS     UINT32_C(3)  /* 切入副环连续确认拍数（60 us） */
#define DPC_PSU_CVCC_RELEASE_TICKS   UINT32_C(25) /* 解除接管连续确认拍数（500 us） */

#define DPC_PSU_VOUT_FILTER_TAPS     UINT32_C(15)   /* 50 kHz 下 15 点抗毛刺均值首陷波点约 3.33 kHz */
#define DPC_PSU_BOOT_CAL_SAMPLES     UINT16_C(1024) /* 上电禁波电流零偏自校准采样帧数 */
#define DPC_PSU_BLEED_SAFE_VOUT_V    (2.0f)         /* 泄放完成安全残压阈值 [V] */
#define DPC_PSU_BLEED_MAX_MS         UINT32_C(3000) /* 最长受控泄放限时 [ms] */
#define DPC_PSU_BLEED_STALL_MS       UINT32_C(100)  /* 外接有源电池防反灌压降检测窗口 [ms] */
#define DPC_PSU_BLEED_MIN_DROP_V     (0.30f)        /* 100 ms 内压降不足 0.30 V 立即关断泄放防烧毁 */

#ifdef __cplusplus
}
#endif

#endif /* DPC_BOARD_BUCK_CVCC_CFG_H */
