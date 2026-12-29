/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpc_motor_id_f32.h
 *  @brief PMSM 分阶段静止注入/旋转反电势参数辨识与电流 PI 自动整定。
 */
#ifndef DPC_MOTOR_ID_F32_H
#define DPC_MOTOR_ID_F32_H
#include "L2/ctrl/controller/dpc_pi_f32.h"
#ifdef __cplusplus
extern "C" {
#endif

#define DPC_MOTOR_ID_RS UINT32_C(1)
#define DPC_MOTOR_ID_LD UINT32_C(2)
#define DPC_MOTOR_ID_LQ UINT32_C(4)
#define DPC_MOTOR_ID_FLUX UINT32_C(8)
#define DPC_MOTOR_ID_ALL UINT32_C(15)

/** 静止注入和旋转测试的采样域；实际注入/卡轴安全需 BSP 保证。 */
typedef struct
{
    dpc_f32_t ts;                             /**< 采样周期 [s]。 */
    dpc_f32_t min_current;                    /**< Rs 最小有用电流 [A]。 */
    dpc_f32_t min_di;                         /**< 电感检测的最小 dI/dt [A/s]。 */
    dpc_f32_t min_omega;                      /**< 旋转磁链标定最低电角速度 [rad/s]。 */
    dpc_f32_t current_limit;                  /**< 测试允许的最大实际电流 [A]。 */
    dpc_f32_t voltage_limit;                  /**< 已扣除逆变器非线性后的电压绝对上限 [V]。 */
    dpc_f32_t rs_max;                         /**< 合理定子电阻上界 [Ω]。 */
    dpc_f32_t inductance_max;                 /**< 合理电感上界 [H]。 */
    dpc_f32_t flux_max;                       /**< 合理永磁磁链上界 [Wb]。 */
    uint32_t  min_samples;                    /**< 每阶段有效样本最少个数 [8,4096]。 */
} dpc_motor_id_cfg_f32_t;

/** 已由外部受控安全注入测试产生的真实同步采样。 */
typedef struct
{
    dpc_f32_t vd;                             /**< d 轴端口电压 [V]。 */
    dpc_f32_t vq;                             /**< q 轴端口电压 [V]。 */
    dpc_f32_t id;                             /**< d 轴电流 [A]。 */
    dpc_f32_t iq;                             /**< q 轴电流 [A]。 */
    dpc_f32_t omega;                          /**< 已可靠观测的电角速度 [rad/s]。 */
    uint32_t  valid;                          /**< ADC 与独立测试硬件联锁已就绪。 */
} dpc_motor_id_sample_f32_t;

/** 辨识结果，valid_mask 每一位表示对应参数已通过回归资格。 */
typedef struct
{
    dpc_f32_t rs;                             /**< 定子相电阻 [Ω]。 */
    dpc_f32_t ld;                             /**< d 轴电感 [H]。 */
    dpc_f32_t lq;                             /**< q 轴电感 [H]。 */
    dpc_f32_t flux;                           /**< 永磁磁链 [Wb]。 */
    uint32_t  valid_mask;                     /**< DPC_MOTOR_ID_* 有效位掩码。 */
} dpc_motor_id_result_f32_t;

/** 单写者累计最小二乘回归及当前辨识阶段。 */
typedef struct
{
    dpc_motor_id_result_f32_t result;         /**< 验收合格的电机参数。 */
    dpc_f32_t                 ts;             /**< 采样周期 [s]，用于尺度归一化回归。 */
    dpc_f32_t                 inv_ts;         /**< 1/Ts [Hz]，初始化预计算。 */
    dpc_f32_t                 min_current;    /**< Rs 资格门限。 */
    dpc_f32_t                 min_di;         /**< 电感辨识激励门限。 */
    dpc_f32_t                 min_omega;      /**< 磁链辨识转速门限。 */
    dpc_f32_t                 current_limit;  /**< 绝对电流上限。 */
    dpc_f32_t                 voltage_limit;  /**< 绝对电压上限。 */
    dpc_f32_t                 rs_max;         /**< 最大电阻。 */
    dpc_f32_t                 inductance_max; /**< 最大电感。 */
    dpc_f32_t                 flux_max;       /**< 最大磁链。 */
    dpc_f32_t                 sum_xy;         /**< 有效采样回归 Σ x*y（Kahan 补偿累加主和）。 */
    dpc_f32_t                 comp_xy;        /**< Σ x*y Kahan 舍入误差补偿项。 */
    dpc_f32_t                 sum_xx;         /**< 激励平方回归 Σ x²（Kahan 补偿累加主和）。 */
    dpc_f32_t                 comp_xx;        /**< Σ x² Kahan 舍入误差补偿项。 */
    dpc_f32_t                 prev_id;        /**< 上次 d 轴电流。 */
    dpc_f32_t                 prev_iq;        /**< 上次 q 轴电流。 */
    uint32_t                  samples;        /**< 当前阶段有效样本计数。 */
    uint32_t                  min_samples;    /**< 最低有效样本数。 */
    uint32_t                  stage;          /**< 当前 RS/LD/LQ/FLUX 阶段。 */
    uint32_t                  primed;         /**< 已建立电流前次差分。 */
    uint32_t                  ready;          /**< 初始化成功。 */
} dpc_motor_id_f32_t;

/** 根据辨识值与期望电流环带宽直接给共享 FOC PI 参数。 */
typedef struct
{
    dpc_pi_cfg_f32_t d;                       /**< d 电流 PI。 */
    dpc_pi_cfg_f32_t q;                       /**< q 电流 PI。 */
    dpc_f32_t        ld;                      /**< d 轴电感 [H]。 */
    dpc_f32_t        lq;                      /**< q 轴电感 [H]。 */
    dpc_f32_t        flux;                    /**< 永磁磁链 [Wb]。 */
} dpc_motor_autotune_out_f32_t;

/** @brief 初始化测试上下限；不会主动执行电机注入。 */
dpc_status_t dpc_motor_id_init_f32(dpc_motor_id_f32_t *id, const dpc_motor_id_cfg_f32_t *cfg);

/** @brief 开始单个测试阶段，必须依次 RS→LD/LQ→FLUX。 */
dpc_status_t dpc_motor_id_begin_f32(dpc_motor_id_f32_t *id, uint32_t stage);

/** @brief 累计一次实际注入的同步测量，非法输入直接拒绝。 */
dpc_status_t dpc_motor_id_sample_f32(dpc_motor_id_f32_t *id, const dpc_motor_id_sample_f32_t *sample);

/** @brief 在已满足激励和样本数量的情况下估计本阶段电机参数。 */
dpc_status_t dpc_motor_id_finish_f32(dpc_motor_id_f32_t *id);

/** @brief 以零极点对消 Kp=Lωc、Ki=Rsωc 整定电流 PI，不能代替实际稳定性实验。
 *  @param[in] bandwidth_hz 期望电流带宽 [Hz]，低于采样率十分之一。
 *  @param[in] voltage_limit 每轴 PI 允许输出 ±电压 [V]。
 */
dpc_status_t dpc_motor_autotune_f32(const dpc_motor_id_result_f32_t *identified, dpc_f32_t ts, dpc_f32_t bandwidth_hz,
                                    dpc_f32_t voltage_limit, dpc_motor_autotune_out_f32_t *out);
#ifdef __cplusplus
}
#endif
#endif
