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
                                                 test/golden/L2/ctrl/controller)
target_link_libraries(dpck_zynq_qemu PRIVATE dpck::dpck)
dpc_quality(dpck_zynq_qemu)

add_executable(dpck_zynq_pil
    "${dpc_pil}/start.S" "${dpc_pil}/board_main.c"
    test/unit/L2/ctrl/controller/dpc_pi_checks.c)
set_target_properties(dpck_zynq_pil PROPERTIES SUFFIX ".elf")
target_include_directories(dpck_zynq_pil PRIVATE test/unit/L2/ctrl/controller
                                                test/golden/L2/ctrl/controller)
target_link_libraries(dpck_zynq_pil PRIVATE dpck::dpck)
dpc_quality(dpck_zynq_pil)

foreach(dpc_zynq_image IN ITEMS dpck_zynq_qemu dpck_zynq_pil)
    dpc_test_assert(${dpc_zynq_image})
    target_link_options(${dpc_zynq_image} PRIVATE -nostartfiles -Wl,--gc-sections
        "-T${dpc_pil}/dpck_zynq.ld" "-Wl,-Map,${DPC_BUILD}/${dpc_zynq_image}.map")
    set_property(TARGET ${dpc_zynq_image} APPEND PROPERTY LINK_DEPENDS "${dpc_pil}/dpck_zynq.ld")
endforeach()

if(DPC_QEMU)
    enable_testing()
    add_test(NAME zynq_pi_qemu
        COMMAND "${Python3_EXECUTABLE}" "${dpc_pil}/run_qemu.py"
                "${DPC_QEMU}" "$<TARGET_FILE:dpck_zynq_qemu>")
    set_tests_properties(zynq_pi_qemu PROPERTIES TIMEOUT 65)
endif()
