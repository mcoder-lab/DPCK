# SPDX-License-Identifier: Apache-2.0
if(NOT CMAKE_SYSTEM_PROCESSOR STREQUAL "armv7-a")
    message(FATAL_ERROR "Use cmake/toolchains/arm-cortex-a9-none-eabi.cmake for Zynq")
endif()
if(NOT DPC_CFG_MOD_PI OR NOT DPC_CFG_CORE_CPU0)
    return()
endif()

set(DPC_QEMU "" CACHE FILEPATH "qemu-system-arm binary")
if(NOT DPC_QEMU)
    find_program(DPC_QEMU_FOUND qemu-system-arm)
    if(DPC_QEMU_FOUND)
        set(DPC_QEMU "${DPC_QEMU_FOUND}")
    endif()
endif()

set(dpc_pil "${DPC_ROOT}/test/pil/zynq7000")
add_executable(dpck_zynq_qemu
    "${dpc_pil}/start.S" "${dpc_pil}/qemu_main.c"
    test/unit/L2/ctrl/controller/dpc_pi_checks.c)
set_target_properties(dpck_zynq_qemu PROPERTIES SUFFIX ".elf")
target_include_directories(dpck_zynq_qemu PRIVATE test/unit/L2/ctrl/controller
                                                 test/golden/L2/ctrl/controller test/support)
target_link_libraries(dpck_zynq_qemu PRIVATE dpck::dpck)
dpc_quality(dpck_zynq_qemu)

add_executable(dpck_zynq_pil
    "${dpc_pil}/start.S" "${dpc_pil}/board_main.c"
    test/unit/L2/ctrl/controller/dpc_pi_checks.c)
set_target_properties(dpck_zynq_pil PROPERTIES SUFFIX ".elf")
target_include_directories(dpck_zynq_pil PRIVATE test/unit/L2/ctrl/controller
                                                test/golden/L2/ctrl/controller test/support)
target_link_libraries(dpck_zynq_pil PRIVATE dpck::dpck)
dpc_quality(dpck_zynq_pil)

if(DPC_CFG_M1)
    foreach(dpc_target IN ITEMS dpck_zynq_qemu dpck_zynq_pil)
        target_sources(${dpc_target} PRIVATE test/unit/dpc_m1_checks.c test/sil/dpc_m1_sil.c)
        target_include_directories(${dpc_target} PRIVATE test/unit test/sil test/support test/golden/L1)
    endforeach()
endif()

if(DPC_CFG_M2_GRID)
    foreach(dpc_target IN ITEMS dpck_zynq_qemu dpck_zynq_pil)
        target_sources(${dpc_target} PRIVATE test/unit/dpc_m2_grid_checks.c)
        target_include_directories(${dpc_target} PRIVATE test/support test/golden/L2/ctrl/observer)
    endforeach()
endif()

if(DPC_CFG_M2_ALGORITHMS)
    foreach(dpc_target IN ITEMS dpck_zynq_qemu dpck_zynq_pil)
        target_sources(${dpc_target} PRIVATE test/unit/dpc_m2_control_checks.c)
        target_include_directories(${dpc_target} PRIVATE test/support test/golden/L2/ctrl/controller)
    endforeach()
endif()

if(DPC_CFG_M2_PFC)
    foreach(dpc_target IN ITEMS dpck_zynq_qemu dpck_zynq_pil)
        target_sources(${dpc_target} PRIVATE test/unit/dpc_m2_pfc_checks.c)
        target_include_directories(${dpc_target} PRIVATE test/support)
    endforeach()
endif()

if(DPC_CFG_M2_HALL)
    foreach(dpc_target IN ITEMS dpck_zynq_qemu dpck_zynq_pil)
        target_sources(${dpc_target} PRIVATE test/unit/dpc_m2_hall_checks.c test/sil/dpc_m2_motor_plant.c)
        target_include_directories(${dpc_target} PRIVATE test/support test/sil)
    endforeach()
endif()

if(DPC_CFG_M2)
    foreach(dpc_target IN ITEMS dpck_zynq_qemu dpck_zynq_pil)
        target_sources(${dpc_target} PRIVATE test/unit/dpc_m2_smo_checks.c
            test/unit/dpc_m2_validation_checks.c test/sil/dpc_m2_motor_plant.c)
        target_include_directories(${dpc_target} PRIVATE test/support test/sil)
    endforeach()
endif()

if(DPC_CFG_M2 AND DPC_CFG_ENABLE_F64)
    foreach(dpc_target IN ITEMS dpck_zynq_qemu dpck_zynq_pil)
        target_sources(${dpc_target} PRIVATE test/unit/dpc_m2_f64_checks.c)
        target_include_directories(${dpc_target} PRIVATE test/support)
    endforeach()
endif()

if(DPC_CFG_APP_DAB_SPS AND DPC_CFG_MOD_FRA AND DPC_CFG_MOD_PFM AND DPC_CFG_MOD_INTERLEAVE AND DPC_CFG_MOD_BURST)
    foreach(dpc_target IN ITEMS dpck_zynq_qemu dpck_zynq_pil)
        target_sources(${dpc_target} PRIVATE test/unit/dpc_m3_dab_checks.c)
        target_include_directories(${dpc_target} PRIVATE test/support)
    endforeach()
endif()

if(DPC_CFG_M3)
    foreach(dpc_target IN ITEMS dpck_zynq_qemu dpck_zynq_pil)
        target_sources(${dpc_target} PRIVATE
            test/unit/dpc_m3_llc_eps_checks.c
            test/unit/dpc_m3_pfc_grid_checks.c
            test/unit/dpc_m3_motor_checks.c
            test/unit/dpc_m3_fra_sweep_checks.c)
        target_include_directories(${dpc_target} PRIVATE test/support)
    endforeach()
endif()

foreach(dpc_zynq_image IN ITEMS dpck_zynq_qemu dpck_zynq_pil)
    dpc_test_assert(${dpc_zynq_image})
    target_link_options(${dpc_zynq_image} PRIVATE -nostartfiles -Wl,--gc-sections
        "-T${dpc_pil}/dpck_zynq.ld" "-Wl,-Map,${DPC_BUILD}/${dpc_zynq_image}.map")
    set_property(TARGET ${dpc_zynq_image} APPEND PROPERTY LINK_DEPENDS "${dpc_pil}/dpck_zynq.ld")
endforeach()

if(DPC_QEMU)
    enable_testing()
    set(dpc_qemu_test zynq_pi_qemu)
    set(dpc_qemu_args)
    if(DPC_CFG_M1)
        set(dpc_qemu_test zynq_m1_qemu)
        set(dpc_qemu_args --require-m1)
    endif()
    if(DPC_CFG_M2_GRID)
        set(dpc_qemu_test zynq_m2_grid_qemu)
        set(dpc_qemu_args --require-m2)
    endif()
    if(DPC_CFG_M2)
        set(dpc_qemu_test zynq_m2_full_qemu)
        set(dpc_qemu_args --require-m2-full)
    endif()
    if(DPC_CFG_APP_DAB_SPS AND DPC_CFG_MOD_FRA AND DPC_CFG_MOD_PFM AND DPC_CFG_MOD_INTERLEAVE AND DPC_CFG_MOD_BURST)
        set(dpc_qemu_test zynq_m3_dab_sps_qemu)
        set(dpc_qemu_args --require-m3-dab)
    endif()
    if(DPC_CFG_M3)
        set(dpc_qemu_test zynq_m3_full_qemu)
        set(dpc_qemu_args --require-m3-full)
    endif()
    add_test(NAME ${dpc_qemu_test}
        COMMAND "${Python3_EXECUTABLE}" "${dpc_pil}/run_qemu.py"
                "${DPC_QEMU}" "$<TARGET_FILE:dpck_zynq_qemu>" ${dpc_qemu_args})
    set_tests_properties(${dpc_qemu_test} PROPERTIES TIMEOUT 180)
endif()