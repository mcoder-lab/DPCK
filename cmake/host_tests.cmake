# SPDX-License-Identifier: Apache-2.0
set(dpc_test_unit "${DPC_ROOT}/test/unit/L2/ctrl/controller")
set(dpc_test_golden "${DPC_ROOT}/test/golden/L2/ctrl/controller")
add_library(dpck_unity STATIC third_party/unity/src/unity.c)
target_include_directories(dpck_unity SYSTEM PUBLIC third_party/unity/src)
# L0 需要真正执行 f64 精度断言；Unity 默认关闭 double 检查。
target_compile_definitions(dpck_unity PRIVATE UNITY_INCLUDE_DOUBLE)
# L0 回归独立于 PI 和旧累计 M 预设，涵盖所有配置的数值/ABI/后端语义。
add_executable(dpck_l0_tests test/unit/L0/core/test_dpc_l0.c)
target_include_directories(dpck_l0_tests PRIVATE test/golden/L0/core test/support)
target_link_libraries(dpck_l0_tests PRIVATE dpck::dpck dpck_unity)
target_compile_definitions(dpck_l0_tests PRIVATE UNITY_INCLUDE_DOUBLE)
dpc_quality(dpck_l0_tests)
dpc_instrument(dpck_l0_tests)
dpc_test_fp_traps(dpck_l0_tests)
add_test(NAME l0_core COMMAND dpck_l0_tests)

# 同一组输入在主机上分别调用实际的 f32 / f64 接口。
if(DPC_CFG_MOD_INTERP1D AND DPC_CFG_MOD_INTERP2D AND DPC_CFG_MOD_MAVG)
    set(numerics_targets)
    set(numerics_omitted)
    if(NOT DPC_CFG_MOD_HPF1)
        list(APPEND numerics_omitted hpf_decay hpf_ripple)
    endif()
    if(NOT DPC_CFG_MOD_RMS)
        list(APPEND numerics_omitted rms_recovery window_crest ac_block)
    endif()
    if(NOT DPC_CFG_MOD_STAT)
        list(APPEND numerics_omitted dc_ripple)
    endif()
    if(NOT DPC_CFG_MOD_ENERGY)
        list(APPEND numerics_omitted energy_reversal energy_split energy_budget energy_precise)
    endif()
    foreach(precision IN ITEMS f32 f64)
        if(precision STREQUAL "f64" AND NOT DPC_CFG_ENABLE_F64)
            continue()
        endif()
        set(probe dpck_numerics_${precision})
        add_executable(${probe} test/numerics/accuracy.c)
        target_include_directories(${probe} PRIVATE test/support)
        target_link_libraries(${probe} PRIVATE dpck::dpck)
        target_compile_definitions(${probe} PRIVATE DPC_PROBE_${precision})
        dpc_quality(${probe})
        dpc_instrument(${probe})
        dpc_test_assert(${probe})
        dpc_test_fp_traps(${probe})
        set(report_command "${Python3_EXECUTABLE}" "${DPC_ROOT}/tools/ci/numerics_report.py"
            "$<TARGET_FILE:${probe}>" "${precision}" "${CMAKE_C_COMPILER_ID}-${CMAKE_C_COMPILER_VERSION}"
            "${DPC_BUILD}/numerics-${precision}.json" ${numerics_omitted})
        add_test(NAME numerics_${precision} COMMAND ${report_command})
        set_tests_properties(numerics_${precision} PROPERTIES LABELS numerics)
        add_custom_target(report_${precision} COMMAND ${report_command} DEPENDS ${probe} VERBATIM)
        list(APPEND numerics_targets report_${precision})
    endforeach()
    add_custom_target(check_numerics DEPENDS ${numerics_targets})
endif()
# B2 数学套件：整组模块独立选择后执行黄金向量与边界测试。
if(DPC_CFG_MOD_CONST AND DPC_CFG_MOD_BASIC AND DPC_CFG_MOD_ANGLE AND DPC_CFG_MOD_TRIG AND
   DPC_CFG_MOD_FASTMATH AND DPC_CFG_MOD_INTERP1D AND DPC_CFG_MOD_POLY AND
   DPC_CFG_MOD_INTERP2D AND DPC_CFG_MOD_MATRIX AND DPC_CFG_MOD_STAT)
    add_executable(dpck_b2_tests test/unit/L1/math/test_dpc_b2_math.c)
    target_include_directories(dpck_b2_tests PRIVATE test/golden/L1/math test/support)
    target_link_libraries(dpck_b2_tests PRIVATE dpck::dpck dpck_unity)
    target_compile_definitions(dpck_b2_tests PRIVATE UNITY_INCLUDE_DOUBLE)
    dpc_quality(dpck_b2_tests)
    dpc_instrument(dpck_b2_tests)
    dpc_test_assert(dpck_b2_tests)
    dpc_test_fp_traps(dpck_b2_tests)
    add_test(NAME b2_math COMMAND dpck_b2_tests)
endif()
# 长跑独立构建，避免普通单元/配置测试每次都重复执行 1e8 步。
if(DPC_CFG_MOD_STAT)
    add_executable(dpck_b2_stat_longrun test/unit/L1/math/test_dpc_stat_longrun.c)
    target_link_libraries(dpck_b2_stat_longrun PRIVATE dpck::dpck)
    dpc_quality(dpck_b2_stat_longrun)
    dpc_test_assert(dpck_b2_stat_longrun)
endif()



# B3 数字信号处理全套测试，只有 13 个 DSP 模块全选后注册。
if(DPC_CFG_MOD_LPF1 AND DPC_CFG_MOD_HPF1 AND DPC_CFG_MOD_BIQUAD AND
   DPC_CFG_MOD_MAVG AND DPC_CFG_MOD_INTEGRATOR AND DPC_CFG_MOD_TRANSFORM AND
   DPC_CFG_MOD_MEDIAN AND DPC_CFG_MOD_DIFF AND DPC_CFG_MOD_GOERTZEL AND
   DPC_CFG_MOD_SYMCOMP AND DPC_CFG_MOD_FIR AND DPC_CFG_MOD_SDFT AND
   DPC_CFG_MOD_KALMAN1)
    add_executable(dpck_b3_tests test/unit/L1/dsp/test_dpc_b3_dsp.c)
    target_include_directories(dpck_b3_tests PRIVATE test/golden/L1/dsp test/support)
    target_link_libraries(dpck_b3_tests PRIVATE dpck::dpck dpck_unity)
    target_compile_definitions(dpck_b3_tests PRIVATE UNITY_INCLUDE_DOUBLE)
    dpc_quality(dpck_b3_tests)
    dpc_instrument(dpck_b3_tests)
    dpc_test_assert(dpck_b3_tests)
    dpc_test_fp_traps(dpck_b3_tests)
    add_test(NAME b3_dsp COMMAND dpck_b3_tests)
endif()
if(DPC_CFG_MOD_MAVG)
    add_executable(dpck_b3_longrun test/unit/L1/dsp/test_dpc_b3_longrun.c)
    target_link_libraries(dpck_b3_longrun PRIVATE dpck::dpck)
    dpc_quality(dpck_b3_longrun)
    dpc_test_assert(dpck_b3_longrun)
endif()

# B4 十六个控制器和参考发生器的黄金/边界/f64 完整验收。
if(DPC_CFG_MOD_PI AND DPC_CFG_MOD_PID AND DPC_CFG_MOD_2P2Z AND DPC_CFG_MOD_3P3Z AND
   DPC_CFG_MOD_PR AND DPC_CFG_MOD_NOTCH AND DPC_CFG_MOD_RAMP AND DPC_CFG_MOD_SOFTSTART AND
   DPC_CFG_MOD_SINEGEN AND DPC_CFG_MOD_SCURVE AND DPC_CFG_MOD_GAINSCHED AND DPC_CFG_MOD_FF AND
   DPC_CFG_MOD_ADRC AND DPC_CFG_MOD_REPETITIVE AND DPC_CFG_MOD_DEADBEAT AND DPC_CFG_MOD_SMC)
    add_executable(dpck_b4_tests test/unit/L2/ctrl/test_dpc_b4_ctrl.c)
    target_include_directories(dpck_b4_tests PRIVATE test/golden/L2/ctrl test/support)
    target_link_libraries(dpck_b4_tests PRIVATE dpck::dpck dpck_unity)
    target_compile_definitions(dpck_b4_tests PRIVATE UNITY_INCLUDE_DOUBLE)
    dpc_quality(dpck_b4_tests)
    dpc_instrument(dpck_b4_tests)
    dpc_test_assert(dpck_b4_tests)
    dpc_test_fp_traps(dpck_b4_tests)
    add_test(NAME b4_control COMMAND dpck_b4_tests)
endif()
# 一亿步长跑单独的 Release 目标，普通 CTest 不执行。
if(DPC_CFG_MOD_PI AND DPC_CFG_MOD_REPETITIVE)
    add_executable(dpck_b4_longrun test/unit/L2/ctrl/test_dpc_b4_longrun.c)
    target_link_libraries(dpck_b4_longrun PRIVATE dpck::dpck)
    dpc_quality(dpck_b4_longrun)
    dpc_test_assert(dpck_b4_longrun)
endif()

# B5 6 个测量/保护旧模块兼容扩展及 6 个新增模块，黄金/f64 验收。
if(DPC_CFG_MOD_ADC_CAL AND DPC_CFG_MOD_RMS AND DPC_CFG_MOD_POWER AND DPC_CFG_MOD_ZCD AND
   DPC_CFG_MOD_THRESH AND DPC_CFG_MOD_FAULT AND DPC_CFG_MOD_NTC AND
   DPC_CFG_MOD_ENERGY AND DPC_CFG_MOD_I2T AND DPC_CFG_MOD_DERATE AND
   DPC_CFG_MOD_THD AND DPC_CFG_MOD_PLAUSIBILITY)
    add_executable(dpck_b5_tests test/unit/L2/pe/test_dpc_b5_pe.c)
    target_include_directories(dpck_b5_tests PRIVATE test/golden/L2/pe test/support)
    target_link_libraries(dpck_b5_tests PRIVATE dpck::dpck dpck_unity)
    target_compile_definitions(dpck_b5_tests PRIVATE UNITY_INCLUDE_DOUBLE)
    dpc_quality(dpck_b5_tests)
    dpc_instrument(dpck_b5_tests)
    dpc_test_assert(dpck_b5_tests)
    dpc_test_fp_traps(dpck_b5_tests)
    add_test(NAME b5_measure_protect COMMAND dpck_b5_tests)
endif()
if(DPC_CFG_MOD_ENERGY AND DPC_CFG_MOD_RMS AND DPC_CFG_MOD_I2T AND DPC_CFG_MOD_PLAUSIBILITY)
    add_executable(dpck_b5_longrun test/unit/L2/pe/test_dpc_b5_longrun.c)
    target_link_libraries(dpck_b5_longrun PRIVATE dpck::dpck)
    dpc_quality(dpck_b5_longrun)
    dpc_test_assert(dpck_b5_longrun)
endif()


# B6 既有同步/观测 6 个扩展 + 9 个新增独立模块，f32/f64 黄金及失锁测试。
if(DPC_CFG_MOD_SRF_PLL AND DPC_CFG_MOD_SOGI_PLL AND DPC_CFG_MOD_ATO AND
   DPC_CFG_MOD_SMO AND DPC_CFG_MOD_FLUX AND DPC_CFG_MOD_FRA AND
   DPC_CFG_MOD_SOGI AND DPC_CFG_MOD_DSOGI_PLL AND DPC_CFG_MOD_FREQMEAS AND
   DPC_CFG_MOD_DOB AND DPC_CFG_MOD_DDSRF_PLL AND DPC_CFG_MOD_SOGI_FLL AND
   DPC_CFG_MOD_EKF AND DPC_CFG_MOD_LUENBERGER AND DPC_CFG_MOD_RELAY_TUNE)
    add_executable(dpck_b6_tests test/unit/L2/ctrl/observer/test_dpc_b6_observer.c
        test/unit/L2/ctrl/observer/dpc_b6_guards.c
        test/unit/L2/ctrl/observer/dpc_b6_statepaths.c)
    target_include_directories(dpck_b6_tests PRIVATE test/golden/L2/ctrl/observer test/support)
    target_link_libraries(dpck_b6_tests PRIVATE dpck::dpck dpck_unity)
    target_compile_definitions(dpck_b6_tests PRIVATE UNITY_INCLUDE_DOUBLE)
    dpc_quality(dpck_b6_tests)
    dpc_instrument(dpck_b6_tests)
    dpc_test_assert(dpck_b6_tests)
    dpc_test_fp_traps(dpck_b6_tests)
    add_test(NAME b6_observer COMMAND dpck_b6_tests)
endif()

if(DPC_CFG_MOD_SOGI AND DPC_CFG_MOD_SOGI_FLL AND
   DPC_CFG_MOD_DOB AND DPC_CFG_MOD_LUENBERGER)
    add_executable(dpck_b6_longrun test/unit/L2/ctrl/observer/test_dpc_b6_longrun.c)
    target_link_libraries(dpck_b6_longrun PRIVATE dpck::dpck)
    dpc_quality(dpck_b6_longrun)
    dpc_test_assert(dpck_b6_longrun)
endif()

# B7 通用调制 7 个既有加固 + 6 个新增独立模块，f32/f64 黄金向量与过调制验证。
if(DPC_CFG_MOD_SVPWM AND DPC_CFG_MOD_DEADTIME_COMP AND DPC_CFG_MOD_PHASE_SHIFT AND
   DPC_CFG_MOD_PHASE_SHIFT_EPS AND DPC_CFG_MOD_PFM AND DPC_CFG_MOD_INTERLEAVE AND
   DPC_CFG_MOD_BURST AND DPC_CFG_MOD_SPWM AND DPC_CFG_MOD_MINPULSE AND
   DPC_CFG_MOD_DPWM AND DPC_CFG_MOD_THI AND DPC_CFG_MOD_OVERMOD AND DPC_CFG_MOD_DITHER)
    add_executable(dpck_b7_tests test/unit/L2/pe/modulation/test_dpc_b7_mod.c
        test/unit/L2/pe/modulation/dpc_b7_guards.c)
    target_include_directories(dpck_b7_tests PRIVATE test/golden/L2/pe test/support)
    target_link_libraries(dpck_b7_tests PRIVATE dpck::dpck dpck_unity)
    target_compile_definitions(dpck_b7_tests PRIVATE UNITY_INCLUDE_DOUBLE)
    dpc_quality(dpck_b7_tests)
    dpc_instrument(dpck_b7_tests)
    dpc_test_assert(dpck_b7_tests)
    dpc_test_fp_traps(dpck_b7_tests)
    add_test(NAME b7_modulation COMMAND dpck_b7_tests)
endif()

if(DPC_CFG_MOD_PFM AND DPC_CFG_MOD_BURST AND DPC_CFG_MOD_DITHER)
    add_executable(dpck_b7_longrun test/unit/L2/pe/modulation/test_dpc_b7_longrun.c)
    target_link_libraries(dpck_b7_longrun PRIVATE dpck::dpck)
    dpc_quality(dpck_b7_longrun)
    dpc_test_assert(dpck_b7_longrun)
endif()

# L3 公共运行框架（app/common）完整单元测试。
if(DPC_CFG_MOD_FSM AND DPC_CFG_MOD_RATEDIV AND DPC_CFG_MOD_PARAM_SHADOW AND
   DPC_CFG_MOD_SEQ AND DPC_CFG_MOD_SCOPE)
    add_executable(dpck_app_common_tests test/unit/L3/app/common/test_dpc_app_common.c)
    target_include_directories(dpck_app_common_tests PRIVATE test/support)
    target_link_libraries(dpck_app_common_tests PRIVATE dpck::dpck dpck_unity)
    dpc_quality(dpck_app_common_tests)
    dpc_instrument(dpck_app_common_tests)
    dpc_test_assert(dpck_app_common_tests)
    dpc_test_fp_traps(dpck_app_common_tests)
    add_test(NAME l3_app_common COMMAND dpck_app_common_tests)
endif()

# L3 数字电源扩展 5 拓扑（FSBB / 交错 Buck / PSFB / 单相逆变 / 三相构网 VSG-PCS）闭环与保护测试。
if(DPC_CFG_APP_FSBB AND DPC_CFG_APP_BUCK_IL AND DPC_CFG_APP_PSFB AND
   DPC_CFG_APP_INV_1PH AND DPC_CFG_APP_VSG_PCS)
    add_executable(dpck_power_ext_tests test/unit/L3/app/power/test_dpc_power_ext.c)
    target_include_directories(dpck_power_ext_tests PRIVATE test/support)
    target_link_libraries(dpck_power_ext_tests PRIVATE dpck::dpck dpck_unity)
    dpc_quality(dpck_power_ext_tests)
    dpc_instrument(dpck_power_ext_tests)
    dpc_test_assert(dpck_power_ext_tests)
    dpc_test_fp_traps(dpck_power_ext_tests)
    add_test(NAME l3_power_ext COMMAND dpck_power_ext_tests)
endif()

# L3 新能源与三电平 Vienna 整流 4 应用（MPPT / 电池充电器 / 双向 DC-DC / Vienna PFC）闭环与保护测试。
if(DPC_CFG_APP_MPPT AND DPC_CFG_APP_CHARGER AND DPC_CFG_APP_BIDIR_DCDC AND DPC_CFG_APP_VIENNA_PFC)
    add_executable(dpck_energy_vienna_tests test/unit/L3/app/power/test_dpc_energy_vienna.c)
    target_include_directories(dpck_energy_vienna_tests PRIVATE test/support)
    target_link_libraries(dpck_energy_vienna_tests PRIVATE dpck::dpck dpck_unity)
    dpc_quality(dpck_energy_vienna_tests)
    dpc_instrument(dpck_energy_vienna_tests)
    dpc_test_assert(dpck_energy_vienna_tests)
    dpc_test_fp_traps(dpck_energy_vienna_tests)
    add_test(NAME l3_energy_vienna COMMAND dpck_energy_vienna_tests)
endif()

# L3 数字电源 v2 扩展 4 拓扑（全桥 LLC / 同步 Boost / 双向 CLLC / 三相双向 AFE）闭环与保护测试。
if(DPC_CFG_APP_LLC_FB AND DPC_CFG_APP_BOOST AND DPC_CFG_APP_CLLC AND DPC_CFG_APP_AFE_3PH)
    add_executable(dpck_power_v2_tests test/unit/L3/app/power/test_dpc_power_v2.c)
    target_include_directories(dpck_power_v2_tests PRIVATE test/support)
    target_link_libraries(dpck_power_v2_tests PRIVATE dpck::dpck dpck_unity)
    dpc_quality(dpck_power_v2_tests)
    dpc_instrument(dpck_power_v2_tests)
    dpc_test_assert(dpck_power_v2_tests)
    dpc_test_fp_traps(dpck_power_v2_tests)
    add_test(NAME l3_power_v2 COMMAND dpck_power_v2_tests)
endif()

# v2.1 可编程多相 CV/CC 同步 Buck、抗毛刺无漂移均值滤波与零停机诊断邮箱单测及闭环测试。
if(DPC_CFG_MOD_GLITCH_MAVG AND DPC_CFG_APP_BUCK_CVCC AND DPC_CFG_MOD_DIAG_MAILBOX AND DPC_CFG_MOD_SCOPE)
    add_executable(dpck_v21_psu_diag_tests test/unit/L3/app/power/test_dpc_v21_psu_diag.c)
    target_include_directories(dpck_v21_psu_diag_tests PRIVATE test/support)
    target_link_libraries(dpck_v21_psu_diag_tests PRIVATE dpck::dpck dpck_unity)
    target_compile_definitions(dpck_v21_psu_diag_tests PRIVATE UNITY_INCLUDE_DOUBLE)
    dpc_quality(dpck_v21_psu_diag_tests)
    dpc_instrument(dpck_v21_psu_diag_tests)
    dpc_test_assert(dpck_v21_psu_diag_tests)
    dpc_test_fp_traps(dpck_v21_psu_diag_tests)
    add_test(NAME l3_v21_psu_diag COMMAND dpck_v21_psu_diag_tests)
endif()

# L3 高端电机与工业伺服 4 应用（IPMSM MTPA+弱磁 / 三环位置伺服 / HFI 无感融合 / BLDC 六步）闭环与保护测试。
if(DPC_CFG_APP_MC_MTPA_FW AND DPC_CFG_APP_MC_SERVO AND DPC_CFG_APP_MC_HFI AND DPC_CFG_APP_MC_BLDC)
    add_executable(dpck_motor_ext_tests test/unit/L3/app/motor/test_dpc_motor_ext.c)
    target_include_directories(dpck_motor_ext_tests PRIVATE test/support)
    target_link_libraries(dpck_motor_ext_tests PRIVATE dpck::dpck dpck_unity)
    dpc_quality(dpck_motor_ext_tests)
    dpc_instrument(dpck_motor_ext_tests)
    dpc_test_assert(dpck_motor_ext_tests)
    dpc_test_fp_traps(dpck_motor_ext_tests)
    add_test(NAME l3_motor_ext COMMAND dpck_motor_ext_tests)
endif()

# 优化套件综合单测（内联 sincos、无扰在线改参、工程边界、Q15/Q31 定点核、L3 统一生命周期）。
if(DPC_CFG_MOD_TRIG AND DPC_CFG_MOD_PI AND DPC_CFG_MOD_PID AND DPC_CFG_MOD_PR AND
   DPC_CFG_MOD_2P2Z AND DPC_CFG_MOD_3P3Z AND DPC_CFG_MOD_NOTCH AND DPC_CFG_MOD_BIQUAD AND
   DPC_CFG_MOD_LPF1 AND DPC_CFG_MOD_ATO AND DPC_CFG_MOD_EKF AND DPC_CFG_MOD_GOERTZEL AND
   DPC_CFG_MOD_SDFT AND DPC_CFG_MOD_SVPWM AND DPC_CFG_MOD_QMATH AND DPC_CFG_MOD_PI_Q31 AND
   DPC_CFG_MOD_SVPWM_Q15 AND DPC_CFG_MOD_APP_COMMON AND DPC_CFG_MOD_PARAM_SHADOW)
    add_executable(dpck_opt_suite_tests test/unit/L2/test_dpc_opt_suite.c)
    target_include_directories(dpck_opt_suite_tests PRIVATE test/support)
    target_link_libraries(dpck_opt_suite_tests PRIVATE dpck::dpck dpck_unity)
    target_compile_definitions(dpck_opt_suite_tests PRIVATE UNITY_INCLUDE_DOUBLE)
    dpc_quality(dpck_opt_suite_tests)
    dpc_instrument(dpck_opt_suite_tests)
    dpc_test_assert(dpck_opt_suite_tests)
    dpc_test_fp_traps(dpck_opt_suite_tests)
    add_test(NAME opt_core_enhancements COMMAND dpck_opt_suite_tests)
endif()

# 非理想硬件效应高保真 SIL 鲁棒性测试（1.5 拍延迟、12-bit ADC 噪声、死区非线性、参数失配、LVRT 与负载阶跃）。
if(DPC_CFG_APP_BUCK AND DPC_CFG_APP_GRID_TIE AND DPC_CFG_APP_VIENNA_PFC AND
   DPC_CFG_APP_MC_FOC AND DPC_CFG_MOD_PARAM_SHADOW)
    add_executable(dpck_nonideal_sil_tests test/unit/L3/app/test_dpc_nonideal_sil.c)
    target_include_directories(dpck_nonideal_sil_tests PRIVATE test/support)
    target_link_libraries(dpck_nonideal_sil_tests PRIVATE dpck::dpck dpck_unity)
    dpc_quality(dpck_nonideal_sil_tests)
    dpc_instrument(dpck_nonideal_sil_tests)
    dpc_test_assert(dpck_nonideal_sil_tests)
    dpc_test_fp_traps(dpck_nonideal_sil_tests)
    add_test(NAME l3_nonideal_sil COMMAND dpck_nonideal_sil_tests)
endif()

include(cmake/module_tests.cmake)

if(DPC_CFG_MOD_PI)
    add_executable(dpck_pi_tests "${dpc_test_unit}/test_dpc_pi.c" "${dpc_test_unit}/dpc_pi_checks.c")
    target_include_directories(dpck_pi_tests PRIVATE "${dpc_test_golden}" test/support)
    target_link_libraries(dpck_pi_tests PRIVATE dpck::dpck dpck_unity)
    dpc_quality(dpck_pi_tests)
    dpc_instrument(dpck_pi_tests)
    dpc_test_assert(dpck_pi_tests)
    dpc_test_fp_traps(dpck_pi_tests)
    add_test(NAME pi_native COMMAND dpck_pi_tests)
endif()

if(DPC_CFG_MOD_INTERP1D AND DPC_CFG_MOD_BIQUAD AND DPC_CFG_MOD_3P3Z AND
   DPC_CFG_MOD_ADC_CAL AND DPC_CFG_MOD_THRESH AND DPC_CFG_APP_MC_FOC AND DPC_CFG_APP_BUCK)
    add_executable(dpck_m1_tests test/unit/test_dpc_m1.c test/unit/dpc_m1_checks.c)
    target_include_directories(dpck_m1_tests PRIVATE test/support test/golden/L1)
    target_link_libraries(dpck_m1_tests PRIVATE dpck::dpck dpck_unity)
    dpc_quality(dpck_m1_tests)
    dpc_instrument(dpck_m1_tests)
    dpc_test_assert(dpck_m1_tests)
    dpc_test_fp_traps(dpck_m1_tests)
    add_test(NAME m1_components COMMAND dpck_m1_tests)
endif()

if(DPC_CFG_MOD_SOGI_PLL AND DPC_CFG_MOD_RMS AND DPC_CFG_MOD_POWER AND DPC_CFG_MOD_ZCD)
    add_executable(dpck_m2_grid_tests test/unit/test_dpc_m2_grid.c test/unit/dpc_m2_grid_checks.c)
    target_include_directories(dpck_m2_grid_tests PRIVATE test/support test/golden/L2/ctrl/observer)
    target_link_libraries(dpck_m2_grid_tests PRIVATE dpck::dpck dpck_unity)
    dpc_quality(dpck_m2_grid_tests)
    dpc_instrument(dpck_m2_grid_tests)
    dpc_test_assert(dpck_m2_grid_tests)
    dpc_test_fp_traps(dpck_m2_grid_tests)
    add_test(NAME m2_grid_components COMMAND dpck_m2_grid_tests)
endif()

if(DPC_CFG_MOD_PR AND DPC_CFG_MOD_NOTCH AND DPC_CFG_MOD_ATO)
    add_executable(dpck_m2_control_tests test/unit/test_dpc_m2_control.c test/unit/dpc_m2_control_checks.c)
    target_include_directories(dpck_m2_control_tests PRIVATE test/support test/golden/L2/ctrl/controller)
    target_link_libraries(dpck_m2_control_tests PRIVATE dpck::dpck dpck_unity)
    dpc_quality(dpck_m2_control_tests)
    dpc_instrument(dpck_m2_control_tests)
    dpc_test_assert(dpck_m2_control_tests)
    dpc_test_fp_traps(dpck_m2_control_tests)
    add_test(NAME m2_control_components COMMAND dpck_m2_control_tests)
endif()

if(DPC_CFG_APP_BOOST_PFC)
    add_executable(dpck_m2_pfc_tests test/unit/test_dpc_m2_pfc.c test/unit/dpc_m2_pfc_checks.c)
    target_include_directories(dpck_m2_pfc_tests PRIVATE test/support)
    target_link_libraries(dpck_m2_pfc_tests PRIVATE dpck::dpck dpck_unity)
    dpc_quality(dpck_m2_pfc_tests)
    dpc_instrument(dpck_m2_pfc_tests)
    dpc_test_assert(dpck_m2_pfc_tests)
    dpc_test_fp_traps(dpck_m2_pfc_tests)
    add_test(NAME m2_pfc_closed_loop COMMAND dpck_m2_pfc_tests)
endif()

if(DPC_CFG_APP_MC_HALL AND DPC_CFG_APP_MC_FOC)
    add_executable(dpck_m2_hall_tests test/unit/test_dpc_m2_hall.c
        test/unit/dpc_m2_hall_checks.c test/sil/dpc_m2_motor_plant.c)
    target_include_directories(dpck_m2_hall_tests PRIVATE test/support test/sil)
    target_link_libraries(dpck_m2_hall_tests PRIVATE dpck::dpck dpck_unity)
    dpc_quality(dpck_m2_hall_tests)
    dpc_instrument(dpck_m2_hall_tests)
    dpc_test_assert(dpck_m2_hall_tests)
    dpc_test_fp_traps(dpck_m2_hall_tests)
    add_test(NAME m2_hall_closed_loop COMMAND dpck_m2_hall_tests)
endif()

if(DPC_CFG_APP_MC_SMO AND DPC_CFG_APP_MC_FOC AND DPC_CFG_MOD_PR AND DPC_CFG_MOD_NOTCH AND
   DPC_CFG_MOD_ATO AND DPC_CFG_MOD_SOGI_PLL)
    add_executable(dpck_m2_smo_tests test/unit/test_dpc_m2_smo.c
        test/unit/dpc_m2_smo_checks.c test/unit/dpc_m2_validation_checks.c
        test/sil/dpc_m2_motor_plant.c)
    target_include_directories(dpck_m2_smo_tests PRIVATE test/support test/sil)
    target_link_libraries(dpck_m2_smo_tests PRIVATE dpck::dpck dpck_unity)
    dpc_quality(dpck_m2_smo_tests)
    dpc_instrument(dpck_m2_smo_tests)
    dpc_test_assert(dpck_m2_smo_tests)
    dpc_test_fp_traps(dpck_m2_smo_tests)
    add_test(NAME m2_smo_startup COMMAND dpck_m2_smo_tests)
endif()

if(DPC_CFG_ENABLE_F64 AND DPC_CFG_MOD_PI AND DPC_CFG_MOD_BIQUAD AND DPC_CFG_MOD_3P3Z AND
   DPC_CFG_MOD_PR AND DPC_CFG_MOD_NOTCH AND DPC_CFG_MOD_SOGI_PLL AND DPC_CFG_MOD_ATO AND
   DPC_CFG_MOD_SMO AND DPC_CFG_MOD_RMS AND DPC_CFG_MOD_POWER AND DPC_CFG_MOD_ZCD AND
   DPC_CFG_MOD_INTERP1D AND DPC_CFG_MOD_ADC_CAL AND DPC_CFG_MOD_THRESH)
    add_executable(dpck_m2_f64_tests test/unit/test_dpc_m2_f64.c test/unit/dpc_m2_f64_checks.c)
    target_include_directories(dpck_m2_f64_tests PRIVATE test/support)
    target_link_libraries(dpck_m2_f64_tests PRIVATE dpck::dpck dpck_unity)
    dpc_quality(dpck_m2_f64_tests)
    dpc_instrument(dpck_m2_f64_tests)
    dpc_test_assert(dpck_m2_f64_tests)
    dpc_test_fp_traps(dpck_m2_f64_tests)
    add_test(NAME m2_f64_numeric COMMAND dpck_m2_f64_tests)
endif()

if(DPC_CFG_APP_DAB_SPS AND DPC_CFG_MOD_FRA AND DPC_CFG_MOD_PFM AND DPC_CFG_MOD_INTERLEAVE AND DPC_CFG_MOD_BURST)
    add_executable(dpck_m3_dab_tests test/unit/test_dpc_m3_dab.c
        test/unit/dpc_m3_dab_checks.c)
    target_include_directories(dpck_m3_dab_tests PRIVATE test/support)
    target_link_libraries(dpck_m3_dab_tests PRIVATE dpck::dpck dpck_unity)
    dpc_quality(dpck_m3_dab_tests)
    dpc_instrument(dpck_m3_dab_tests)
    dpc_test_assert(dpck_m3_dab_tests)
    dpc_test_fp_traps(dpck_m3_dab_tests)
    add_test(NAME m3_dab_sps_closed_loop COMMAND dpck_m3_dab_tests)
endif()

if(DPC_CFG_APP_DAB_EPS AND DPC_CFG_APP_LLC AND DPC_CFG_APP_TOTEM_PFC AND
   DPC_CFG_APP_GRID_TIE AND DPC_CFG_APP_MOTOR_ID AND DPC_CFG_MOD_FOC_CURRENT AND DPC_CFG_MOD_FLUX AND
   DPC_CFG_MOD_FRA AND DPC_CFG_MOD_PFM AND DPC_CFG_MOD_BURST AND DPC_CFG_MOD_INTERLEAVE)
    add_executable(dpck_m3_full_tests test/unit/test_dpc_m3_full.c
        test/unit/dpc_m3_llc_eps_checks.c
        test/unit/dpc_m3_pfc_grid_checks.c
        test/unit/dpc_m3_motor_checks.c
        test/unit/dpc_m3_fra_sweep_checks.c)
    target_include_directories(dpck_m3_full_tests PRIVATE test/support)
    target_link_libraries(dpck_m3_full_tests PRIVATE dpck::dpck dpck_unity)
    dpc_quality(dpck_m3_full_tests)
    dpc_instrument(dpck_m3_full_tests)
    dpc_test_assert(dpck_m3_full_tests)
    dpc_test_fp_traps(dpck_m3_full_tests)
    add_test(NAME m3_full_sil_closed_loop COMMAND dpck_m3_full_tests)
endif()

if(DPC_CFG_MOD_PI)
    add_executable(dpck_generated_tests
        "${dpc_test_unit}/test_dpc_pi_generated.c" src/L2/ctrl/controller/dpc_pi_f64.c)
    target_link_libraries(dpck_generated_tests PRIVATE dpck::dpck)
    dpc_quality(dpck_generated_tests)
    dpc_instrument(dpck_generated_tests)
    dpc_test_assert(dpck_generated_tests)
    add_test(NAME pi_generated_f64 COMMAND dpck_generated_tests)
endif()

add_executable(dpck_cpp_headers test/unit/header_cpp.cpp)
set_target_properties(dpck_cpp_headers PROPERTIES CXX_STANDARD 11 CXX_STANDARD_REQUIRED YES
                                               CXX_EXTENSIONS NO)
if(MSVC)
    target_compile_options(dpck_cpp_headers PRIVATE /utf-8)
endif()
target_link_libraries(dpck_cpp_headers PRIVATE dpck::dpck)
dpc_instrument(dpck_cpp_headers)
dpc_test_assert(dpck_cpp_headers)
add_test(NAME cpp_headers COMMAND dpck_cpp_headers)

file(GLOB_RECURSE dpc_public_headers CONFIGURE_DEPENDS
    RELATIVE "${DPC_ROOT}/include" "${DPC_ROOT}/include/*.h")
foreach(dpc_header IN LISTS dpc_public_headers)
    string(MAKE_C_IDENTIFIER "${dpc_header}" dpc_id)
    foreach(dpc_extension IN ITEMS c cpp)
        set(dpc_probe "${DPC_BUILD}/header_checks/${dpc_id}.${dpc_extension}")
        file(GENERATE OUTPUT "${dpc_probe}"
             CONTENT "#include \"${dpc_header}\"\ntypedef char dpc_header_check_t;\n")
        list(APPEND dpc_header_probes "${dpc_probe}")
    endforeach()
endforeach()
add_library(dpck_header_checks OBJECT ${dpc_header_probes})
target_link_libraries(dpck_header_checks PRIVATE dpck::dpck)
set_target_properties(dpck_header_checks PROPERTIES CXX_STANDARD 11 CXX_STANDARD_REQUIRED YES
                                                   CXX_EXTENSIONS NO)
if(MSVC)
    target_compile_options(dpck_header_checks PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/utf-8>")
endif()
dpc_quality(dpck_header_checks)
