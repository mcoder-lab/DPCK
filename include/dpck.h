/* SPDX-License-Identifier: Apache-2.0 */
/** @file dpck.h
 *  @brief 确定当前配置下可用的公共接口（由 tools/meta/sync_modules.py 根据 modules.json 生成）。
 */
#ifndef DPCK_H
#define DPCK_H

#include "L0/core/dpc_types.h"
#include "L0/core/dpc_version.h"

#if DPC_CFG_ENABLE_F64
#if DPC_CFG_MOD_BIQUAD
#include "L1/dsp/dpc_biquad_f64.h"
#endif
#if DPC_CFG_MOD_DIFF
#include "L1/dsp/dpc_diff_f64.h"
#endif
#if DPC_CFG_MOD_FIR
#include "L1/dsp/dpc_fir_f64.h"
#endif
#if DPC_CFG_MOD_GLITCH_MAVG
#include "L1/dsp/dpc_glitch_mavg_f64.h"
#endif
#if DPC_CFG_MOD_GOERTZEL
#include "L1/dsp/dpc_goertzel_f64.h"
#endif
#if DPC_CFG_MOD_HPF1
#include "L1/dsp/dpc_hpf1_f64.h"
#endif
#if DPC_CFG_MOD_INTEGRATOR
#include "L1/dsp/dpc_integrator_f64.h"
#endif
#if DPC_CFG_MOD_KALMAN1
#include "L1/dsp/dpc_kalman1_f64.h"
#endif
#if DPC_CFG_MOD_LPF1
#include "L1/dsp/dpc_lpf1_f64.h"
#endif
#if DPC_CFG_MOD_MAVG
#include "L1/dsp/dpc_mavg_f64.h"
#endif
#if DPC_CFG_MOD_MEDIAN
#include "L1/dsp/dpc_median_f64.h"
#endif
#if DPC_CFG_MOD_SDFT
#include "L1/dsp/dpc_sdft_f64.h"
#endif
#if DPC_CFG_MOD_SYMCOMP
#include "L1/dsp/dpc_symcomp_f64.h"
#endif
#if DPC_CFG_MOD_TRANSFORM
#include "L1/dsp/dpc_transform_f64.h"
#endif
#if DPC_CFG_MOD_ANGLE
#include "L1/math/dpc_angle_f64.h"
#endif
#if DPC_CFG_MOD_BASIC
#include "L1/math/dpc_basic_f64.h"
#endif
#if DPC_CFG_MOD_CONST
#include "L1/math/dpc_const_f64.h"
#endif
#if DPC_CFG_MOD_FASTMATH
#include "L1/math/dpc_fastmath_f64.h"
#endif
#if DPC_CFG_MOD_INTERP1D
#include "L1/math/dpc_interp1d_f64.h"
#endif
#if DPC_CFG_MOD_INTERP2D
#include "L1/math/dpc_interp2d_f64.h"
#endif
#if DPC_CFG_MOD_MATRIX
#include "L1/math/dpc_matrix_f64.h"
#endif
#if DPC_CFG_MOD_POLY
#include "L1/math/dpc_poly_f64.h"
#endif
#if DPC_CFG_MOD_STAT
#include "L1/math/dpc_stat_f64.h"
#endif
#if DPC_CFG_MOD_TRIG
#include "L1/math/dpc_trig_f64.h"
#endif
#if DPC_CFG_MOD_2P2Z
#include "L2/ctrl/controller/dpc_2p2z_f64.h"
#endif
#if DPC_CFG_MOD_3P3Z
#include "L2/ctrl/controller/dpc_3p3z_f64.h"
#endif
#if DPC_CFG_MOD_ADRC
#include "L2/ctrl/controller/dpc_adrc_f64.h"
#endif
#if DPC_CFG_MOD_DEADBEAT
#include "L2/ctrl/controller/dpc_deadbeat_f64.h"
#endif
#if DPC_CFG_MOD_FF
#include "L2/ctrl/controller/dpc_ff_f64.h"
#endif
#if DPC_CFG_MOD_GAINSCHED
#include "L2/ctrl/controller/dpc_gainsched_f64.h"
#endif
#if DPC_CFG_MOD_NOTCH
#include "L2/ctrl/controller/dpc_notch_f64.h"
#endif
#if DPC_CFG_MOD_PI
#include "L2/ctrl/controller/dpc_pi_f64.h"
#endif
#if DPC_CFG_MOD_PID
#include "L2/ctrl/controller/dpc_pid_f64.h"
#endif
#if DPC_CFG_MOD_PR
#include "L2/ctrl/controller/dpc_pr_f64.h"
#endif
#if DPC_CFG_MOD_REPETITIVE
#include "L2/ctrl/controller/dpc_repetitive_f64.h"
#endif
#if DPC_CFG_MOD_SMC
#include "L2/ctrl/controller/dpc_smc_f64.h"
#endif
#if DPC_CFG_MOD_ATO
#include "L2/ctrl/observer/dpc_ato_f64.h"
#endif
#if DPC_CFG_MOD_DDSRF_PLL
#include "L2/ctrl/observer/dpc_ddsrf_pll_f64.h"
#endif
#if DPC_CFG_MOD_DOB
#include "L2/ctrl/observer/dpc_dob_f64.h"
#endif
#if DPC_CFG_MOD_DSOGI_PLL
#include "L2/ctrl/observer/dpc_dsogi_pll_f64.h"
#endif
#if DPC_CFG_MOD_EKF
#include "L2/ctrl/observer/dpc_ekf_f64.h"
#endif
#if DPC_CFG_MOD_FLUX
#include "L2/ctrl/observer/dpc_flux_f64.h"
#endif
#if DPC_CFG_MOD_FRA
#include "L2/ctrl/observer/dpc_fra_f64.h"
#endif
#if DPC_CFG_MOD_FREQMEAS
#include "L2/ctrl/observer/dpc_freqmeas_f64.h"
#endif
#if DPC_CFG_MOD_LUENBERGER
#include "L2/ctrl/observer/dpc_luenberger_f64.h"
#endif
#if DPC_CFG_MOD_RELAY_TUNE
#include "L2/ctrl/observer/dpc_relay_tune_f64.h"
#endif
#if DPC_CFG_MOD_SMO
#include "L2/ctrl/observer/dpc_smo_f64.h"
#endif
#if DPC_CFG_MOD_SOGI
#include "L2/ctrl/observer/dpc_sogi_f64.h"
#endif
#if DPC_CFG_MOD_SOGI_FLL
#include "L2/ctrl/observer/dpc_sogi_fll_f64.h"
#endif
#if DPC_CFG_MOD_SOGI_PLL
#include "L2/ctrl/observer/dpc_sogi_pll_f64.h"
#endif
#if DPC_CFG_MOD_SRF_PLL
#include "L2/ctrl/observer/dpc_srf_pll_f64.h"
#endif
#if DPC_CFG_MOD_RAMP
#include "L2/ctrl/ref/dpc_ramp_f64.h"
#endif
#if DPC_CFG_MOD_SCURVE
#include "L2/ctrl/ref/dpc_scurve_f64.h"
#endif
#if DPC_CFG_MOD_SINEGEN
#include "L2/ctrl/ref/dpc_sinegen_f64.h"
#endif
#if DPC_CFG_MOD_SOFTSTART
#include "L2/ctrl/ref/dpc_softstart_f64.h"
#endif
#if DPC_CFG_MOD_ADC_CAL
#include "L2/pe/measure/dpc_adc_cal_f64.h"
#endif
#if DPC_CFG_MOD_ENERGY
#include "L2/pe/measure/dpc_energy_f64.h"
#endif
#if DPC_CFG_MOD_NTC
#include "L2/pe/measure/dpc_ntc_f64.h"
#endif
#if DPC_CFG_MOD_POWER
#include "L2/pe/measure/dpc_power_f64.h"
#endif
#if DPC_CFG_MOD_RMS
#include "L2/pe/measure/dpc_rms_f64.h"
#endif
#if DPC_CFG_MOD_THD
#include "L2/pe/measure/dpc_thd_f64.h"
#endif
#if DPC_CFG_MOD_ZCD
#include "L2/pe/measure/dpc_zcd_f64.h"
#endif
#if DPC_CFG_MOD_BURST
#include "L2/pe/modulation/dpc_burst_f64.h"
#endif
#if DPC_CFG_MOD_DEADTIME_COMP
#include "L2/pe/modulation/dpc_deadtime_comp_f64.h"
#endif
#if DPC_CFG_MOD_DITHER
#include "L2/pe/modulation/dpc_dither_f64.h"
#endif
#if DPC_CFG_MOD_DPWM
#include "L2/pe/modulation/dpc_dpwm_f64.h"
#endif
#if DPC_CFG_MOD_INTERLEAVE
#include "L2/pe/modulation/dpc_interleave_f64.h"
#endif
#if DPC_CFG_MOD_MINPULSE
#include "L2/pe/modulation/dpc_minpulse_f64.h"
#endif
#if DPC_CFG_MOD_OVERMOD
#include "L2/pe/modulation/dpc_overmod_f64.h"
#endif
#if DPC_CFG_MOD_PFM
#include "L2/pe/modulation/dpc_pfm_f64.h"
#endif
#if DPC_CFG_MOD_PHASE_SHIFT
#include "L2/pe/modulation/dpc_phase_shift_f64.h"
#endif
#if DPC_CFG_MOD_PHASE_SHIFT_EPS
#include "L2/pe/modulation/dpc_phase_shift_eps_f64.h"
#endif
#if DPC_CFG_MOD_SPWM
#include "L2/pe/modulation/dpc_spwm_f64.h"
#endif
#if DPC_CFG_MOD_SVPWM
#include "L2/pe/modulation/dpc_svpwm_f64.h"
#endif
#if DPC_CFG_MOD_THI
#include "L2/pe/modulation/dpc_thi_f64.h"
#endif
#if DPC_CFG_MOD_DERATE
#include "L2/pe/protect/dpc_derate_f64.h"
#endif
#if DPC_CFG_MOD_I2T
#include "L2/pe/protect/dpc_i2t_f64.h"
#endif
#if DPC_CFG_MOD_PLAUSIBILITY
#include "L2/pe/protect/dpc_plausibility_f64.h"
#endif
#if DPC_CFG_MOD_THRESH
#include "L2/pe/protect/dpc_thresh_f64.h"
#endif
#endif

#if DPC_CFG_MOD_BIQUAD
#include "L1/dsp/dpc_biquad_f32.h"
#endif
#if DPC_CFG_MOD_DIFF
#include "L1/dsp/dpc_diff_f32.h"
#endif
#if DPC_CFG_MOD_FIR
#include "L1/dsp/dpc_fir_f32.h"
#endif
#if DPC_CFG_MOD_GLITCH_MAVG
#include "L1/dsp/dpc_glitch_mavg_f32.h"
#endif
#if DPC_CFG_MOD_GOERTZEL
#include "L1/dsp/dpc_goertzel_f32.h"
#endif
#if DPC_CFG_MOD_HPF1
#include "L1/dsp/dpc_hpf1_f32.h"
#endif
#if DPC_CFG_MOD_INTEGRATOR
#include "L1/dsp/dpc_integrator_f32.h"
#endif
#if DPC_CFG_MOD_KALMAN1
#include "L1/dsp/dpc_kalman1_f32.h"
#endif
#if DPC_CFG_MOD_LPF1
#include "L1/dsp/dpc_lpf1_f32.h"
#endif
#if DPC_CFG_MOD_MAVG
#include "L1/dsp/dpc_mavg_f32.h"
#endif
#if DPC_CFG_MOD_MEDIAN
#include "L1/dsp/dpc_median_f32.h"
#endif
#if DPC_CFG_MOD_SDFT
#include "L1/dsp/dpc_sdft_f32.h"
#endif
#if DPC_CFG_MOD_SYMCOMP
#include "L1/dsp/dpc_symcomp_f32.h"
#endif
#if DPC_CFG_MOD_TRANSFORM
#include "L1/dsp/dpc_transform_f32.h"
#endif
#if DPC_CFG_MOD_ANGLE
#include "L1/math/dpc_angle_f32.h"
#endif
#if DPC_CFG_MOD_BASIC
#include "L1/math/dpc_basic_f32.h"
#endif
#if DPC_CFG_MOD_CONST
#include "L1/math/dpc_const_f32.h"
#endif
#if DPC_CFG_MOD_FASTMATH
#include "L1/math/dpc_fastmath_f32.h"
#endif
#if DPC_CFG_MOD_INTERP1D
#include "L1/math/dpc_interp1d_f32.h"
#endif
#if DPC_CFG_MOD_INTERP2D
#include "L1/math/dpc_interp2d_f32.h"
#endif
#if DPC_CFG_MOD_MATRIX
#include "L1/math/dpc_matrix_f32.h"
#endif
#if DPC_CFG_MOD_POLY
#include "L1/math/dpc_poly_f32.h"
#endif
#if DPC_CFG_MOD_QMATH
#include "L1/math/dpc_qmath.h"
#endif
#if DPC_CFG_MOD_STAT
#include "L1/math/dpc_stat_f32.h"
#endif
#if DPC_CFG_MOD_TRIG
#include "L1/math/dpc_trig_f32.h"
#endif
#if DPC_CFG_MOD_2P2Z
#include "L2/ctrl/controller/dpc_2p2z_f32.h"
#endif
#if DPC_CFG_MOD_3P3Z
#include "L2/ctrl/controller/dpc_3p3z_f32.h"
#endif
#if DPC_CFG_MOD_ADRC
#include "L2/ctrl/controller/dpc_adrc_f32.h"
#endif
#if DPC_CFG_MOD_DEADBEAT
#include "L2/ctrl/controller/dpc_deadbeat_f32.h"
#endif
#if DPC_CFG_MOD_FF
#include "L2/ctrl/controller/dpc_ff_f32.h"
#endif
#if DPC_CFG_MOD_GAINSCHED
#include "L2/ctrl/controller/dpc_gainsched_f32.h"
#endif
#if DPC_CFG_MOD_NOTCH
#include "L2/ctrl/controller/dpc_notch_f32.h"
#endif
#if DPC_CFG_MOD_PI
#include "L2/ctrl/controller/dpc_pi.h"
#endif
#if DPC_CFG_MOD_PID
#include "L2/ctrl/controller/dpc_pid_f32.h"
#endif
#if DPC_CFG_MOD_PI_Q31
#include "L2/ctrl/controller/dpc_pi_q31.h"
#endif
#if DPC_CFG_MOD_PR
#include "L2/ctrl/controller/dpc_pr_f32.h"
#endif
#if DPC_CFG_MOD_REPETITIVE
#include "L2/ctrl/controller/dpc_repetitive_f32.h"
#endif
#if DPC_CFG_MOD_SMC
#include "L2/ctrl/controller/dpc_smc_f32.h"
#endif
#if DPC_CFG_MOD_ATO
#include "L2/ctrl/observer/dpc_ato_f32.h"
#endif
#if DPC_CFG_MOD_DDSRF_PLL
#include "L2/ctrl/observer/dpc_ddsrf_pll_f32.h"
#endif
#if DPC_CFG_MOD_DOB
#include "L2/ctrl/observer/dpc_dob_f32.h"
#endif
#if DPC_CFG_MOD_DSOGI_PLL
#include "L2/ctrl/observer/dpc_dsogi_pll_f32.h"
#endif
#if DPC_CFG_MOD_EKF
#include "L2/ctrl/observer/dpc_ekf_f32.h"
#endif
#if DPC_CFG_MOD_FLUX
#include "L2/ctrl/observer/dpc_flux_f32.h"
#endif
#if DPC_CFG_MOD_FRA
#include "L2/ctrl/observer/dpc_fra_f32.h"
#endif
#if DPC_CFG_MOD_FREQMEAS
#include "L2/ctrl/observer/dpc_freqmeas_f32.h"
#endif
#if DPC_CFG_MOD_LUENBERGER
#include "L2/ctrl/observer/dpc_luenberger_f32.h"
#endif
#if DPC_CFG_MOD_RELAY_TUNE
#include "L2/ctrl/observer/dpc_relay_tune_f32.h"
#endif
#if DPC_CFG_MOD_SMO
#include "L2/ctrl/observer/dpc_smo_f32.h"
#endif
#if DPC_CFG_MOD_SOGI
#include "L2/ctrl/observer/dpc_sogi_f32.h"
#endif
#if DPC_CFG_MOD_SOGI_FLL
#include "L2/ctrl/observer/dpc_sogi_fll_f32.h"
#endif
#if DPC_CFG_MOD_SOGI_PLL
#include "L2/ctrl/observer/dpc_sogi_pll_f32.h"
#endif
#if DPC_CFG_MOD_SRF_PLL
#include "L2/ctrl/observer/dpc_srf_pll_f32.h"
#endif
#if DPC_CFG_MOD_RAMP
#include "L2/ctrl/ref/dpc_ramp_f32.h"
#endif
#if DPC_CFG_MOD_SCURVE
#include "L2/ctrl/ref/dpc_scurve_f32.h"
#endif
#if DPC_CFG_MOD_SINEGEN
#include "L2/ctrl/ref/dpc_sinegen_f32.h"
#endif
#if DPC_CFG_MOD_SOFTSTART
#include "L2/ctrl/ref/dpc_softstart_f32.h"
#endif
#if DPC_CFG_MOD_ADC_CAL
#include "L2/pe/measure/dpc_adc_cal_f32.h"
#endif
#if DPC_CFG_MOD_ENERGY
#include "L2/pe/measure/dpc_energy_f32.h"
#endif
#if DPC_CFG_MOD_NTC
#include "L2/pe/measure/dpc_ntc_f32.h"
#endif
#if DPC_CFG_MOD_POWER
#include "L2/pe/measure/dpc_power_f32.h"
#endif
#if DPC_CFG_MOD_RMS
#include "L2/pe/measure/dpc_rms_f32.h"
#endif
#if DPC_CFG_MOD_THD
#include "L2/pe/measure/dpc_thd_f32.h"
#endif
#if DPC_CFG_MOD_ZCD
#include "L2/pe/measure/dpc_zcd_f32.h"
#endif
#if DPC_CFG_MOD_BURST
#include "L2/pe/modulation/dpc_burst_f32.h"
#endif
#if DPC_CFG_MOD_DEADTIME_COMP
#include "L2/pe/modulation/dpc_deadtime_comp_f32.h"
#endif
#if DPC_CFG_MOD_DITHER
#include "L2/pe/modulation/dpc_dither_f32.h"
#endif
#if DPC_CFG_MOD_DPWM
#include "L2/pe/modulation/dpc_dpwm_f32.h"
#endif
#if DPC_CFG_MOD_INTERLEAVE
#include "L2/pe/modulation/dpc_interleave_f32.h"
#endif
#if DPC_CFG_MOD_MINPULSE
#include "L2/pe/modulation/dpc_minpulse_f32.h"
#endif
#if DPC_CFG_MOD_OVERMOD
#include "L2/pe/modulation/dpc_overmod_f32.h"
#endif
#if DPC_CFG_MOD_PFM
#include "L2/pe/modulation/dpc_pfm_f32.h"
#endif
#if DPC_CFG_MOD_PHASE_SHIFT
#include "L2/pe/modulation/dpc_phase_shift_f32.h"
#endif
#if DPC_CFG_MOD_PHASE_SHIFT_EPS
#include "L2/pe/modulation/dpc_phase_shift_eps_f32.h"
#endif
#if DPC_CFG_MOD_SPWM
#include "L2/pe/modulation/dpc_spwm_f32.h"
#endif
#if DPC_CFG_MOD_SVPWM
#include "L2/pe/modulation/dpc_svpwm_f32.h"
#endif
#if DPC_CFG_MOD_SVPWM_Q15
#include "L2/pe/modulation/dpc_svpwm_q15.h"
#endif
#if DPC_CFG_MOD_THI
#include "L2/pe/modulation/dpc_thi_f32.h"
#endif
#if DPC_CFG_MOD_DERATE
#include "L2/pe/protect/dpc_derate_f32.h"
#endif
#if DPC_CFG_MOD_FAULT
#include "L2/pe/protect/dpc_fault.h"
#endif
#if DPC_CFG_MOD_I2T
#include "L2/pe/protect/dpc_i2t_f32.h"
#endif
#if DPC_CFG_MOD_PLAUSIBILITY
#include "L2/pe/protect/dpc_plausibility_f32.h"
#endif
#if DPC_CFG_MOD_THRESH
#include "L2/pe/protect/dpc_thresh_f32.h"
#endif
#if DPC_CFG_MOD_APP_COMMON
#include "L3/app/common/dpc_app_common.h"
#endif
#if DPC_CFG_MOD_DIAG_MAILBOX
#include "L3/app/common/dpc_diag_mailbox_f32.h"
#endif
#if DPC_CFG_MOD_FSM
#include "L3/app/common/dpc_fsm.h"
#endif
#if DPC_CFG_MOD_PARAM_SHADOW
#include "L3/app/common/dpc_param_shadow.h"
#endif
#if DPC_CFG_MOD_RATEDIV
#include "L3/app/common/dpc_ratediv.h"
#endif
#if DPC_CFG_MOD_SCOPE
#include "L3/app/common/dpc_scope_f32.h"
#endif
#if DPC_CFG_MOD_SEQ
#include "L3/app/common/dpc_seq.h"
#endif
#if DPC_CFG_APP_MC_BLDC
#include "L3/app/motor/bldc/dpc_mc_bldc_f32.h"
#endif
#if DPC_CFG_APP_MC_FOC
#include "L3/app/motor/foc/dpc_mc_foc_f32.h"
#endif
#if DPC_CFG_APP_MC_HALL
#include "L3/app/motor/foc/dpc_mc_hall_f32.h"
#endif
#if DPC_CFG_APP_MC_HFI
#include "L3/app/motor/foc/dpc_mc_hfi_f32.h"
#endif
#if DPC_CFG_APP_MC_MTPA_FW
#include "L3/app/motor/foc/dpc_mc_mtpa_fw_f32.h"
#endif
#if DPC_CFG_APP_MC_SMO
#include "L3/app/motor/foc/dpc_mc_smo_f32.h"
#endif
#if DPC_CFG_MOD_FOC_CURRENT
#include "L3/app/motor/foc/dpc_foc_current_f32.h"
#endif
#if DPC_CFG_APP_MOTOR_ID
#include "L3/app/motor/ident/dpc_motor_id_f32.h"
#endif
#if DPC_CFG_MOD_ENC_INC
#include "L3/app/motor/sensor/dpc_enc_inc_f32.h"
#endif
#if DPC_CFG_MOD_HALL
#include "L3/app/motor/sensor/dpc_hall_f32.h"
#endif
#if DPC_CFG_APP_MC_SERVO
#include "L3/app/motor/servo/dpc_mc_servo_f32.h"
#endif
#if DPC_CFG_APP_GRID_TIE
#include "L3/app/power/dcac/dpc_grid_tie_f32.h"
#endif
#if DPC_CFG_APP_INV_1PH
#include "L3/app/power/dcac/dpc_inv_1ph_f32.h"
#endif
#if DPC_CFG_APP_VSG_PCS
#include "L3/app/power/dcac/dpc_vsg_pcs_f32.h"
#endif
#if DPC_CFG_APP_BOOST
#include "L3/app/power/dcdc/dpc_boost_f32.h"
#endif
#if DPC_CFG_APP_BUCK
#include "L3/app/power/dcdc/dpc_buck_f32.h"
#endif
#if DPC_CFG_APP_BUCK_CVCC
#include "L3/app/power/dcdc/dpc_buck_cvcc_f32.h"
#endif
#if DPC_CFG_APP_BUCK_IL
#include "L3/app/power/dcdc/dpc_buck_il_f32.h"
#endif
#if DPC_CFG_APP_CLLC
#include "L3/app/power/dcdc/dpc_cllc_f32.h"
#endif
#if DPC_CFG_APP_DAB_EPS
#include "L3/app/power/dcdc/dpc_dab_eps_f32.h"
#endif
#if DPC_CFG_APP_DAB_SPS
#include "L3/app/power/dcdc/dpc_dab_sps_f32.h"
#endif
#if DPC_CFG_APP_FSBB
#include "L3/app/power/dcdc/dpc_fsbb_f32.h"
#endif
#if DPC_CFG_APP_LLC
#include "L3/app/power/dcdc/dpc_llc_f32.h"
#endif
#if DPC_CFG_APP_LLC_FB
#include "L3/app/power/dcdc/dpc_llc_fb_f32.h"
#endif
#if DPC_CFG_APP_PSFB
#include "L3/app/power/dcdc/dpc_psfb_f32.h"
#endif
#if DPC_CFG_APP_BIDIR_DCDC
#include "L3/app/power/energy/dpc_bidir_dcdc_f32.h"
#endif
#if DPC_CFG_APP_CHARGER
#include "L3/app/power/energy/dpc_charger_f32.h"
#endif
#if DPC_CFG_APP_MPPT
#include "L3/app/power/energy/dpc_mppt_f32.h"
#endif
#if DPC_CFG_APP_AFE_3PH
#include "L3/app/power/pfc/dpc_afe_3ph_f32.h"
#endif
#if DPC_CFG_APP_BOOST_PFC
#include "L3/app/power/pfc/dpc_boost_pfc_f32.h"
#endif
#if DPC_CFG_APP_TOTEM_PFC
#include "L3/app/power/pfc/dpc_totem_pfc_f32.h"
#endif
#if DPC_CFG_APP_VIENNA_PFC
#include "L3/app/power/pfc/dpc_vienna_pfc_f32.h"
#endif

#endif
