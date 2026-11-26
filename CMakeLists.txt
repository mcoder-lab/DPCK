# SPDX-License-Identifier: Apache-2.0
cmake_minimum_required(VERSION 3.20)
project(dpck VERSION 2.0.0 LANGUAGES NONE)

set(DPC_ROOT "${CMAKE_CURRENT_SOURCE_DIR}")
set(DPC_BUILD "${CMAKE_CURRENT_BINARY_DIR}")
find_package(Python3 3.10 REQUIRED COMPONENTS Interpreter)
include(cmake/kconfig.cmake)
install(FILES LICENSE NOTICE DESTINATION share/dpck)

if(DPC_CFG_PLATFORM_F2837XS)
    include(cmake/c2000.cmake)
    return()
endif()

enable_language(C)
if(DPC_CFG_PLATFORM_ZYNQ7000)
    enable_language(ASM)
endif()

option(DPC_SANITIZE "Enable ASan and UBSan on supported POSIX hosts" OFF)
option(DPC_COVERAGE "Enable GCC/gcov coverage instrumentation" OFF)
option(DPC_FLOAT_TRAPS "Enable floating-point traps in glibc or Windows x64 host tests" OFF)
if(DPC_SANITIZE AND (NOT DPC_CFG_PLATFORM_HOST OR WIN32))
    message(FATAL_ERROR "DPC_SANITIZE requires GCC or Clang on a POSIX host")
endif()
if(DPC_COVERAGE AND (NOT DPC_CFG_PLATFORM_HOST OR NOT CMAKE_C_COMPILER_ID STREQUAL "GNU"))
    message(FATAL_ERROR "DPC_COVERAGE requires host GCC")
endif()

include(cmake/quality.cmake)

add_library(dpck STATIC ${DPC_CPU_SOURCES})
add_library(dpck::dpck ALIAS dpck)
# 即使旧 Windows 构建缓存中的对象路径大小写不同，重新生成配置也必须重编译。
set_property(SOURCE ${DPC_CPU_SOURCES} APPEND PROPERTY OBJECT_DEPENDS
    "${DPC_BUILD}/generated/L0/core/dpc_autoconf.h")
set_target_properties(dpck PROPERTIES ARCHIVE_OUTPUT_DIRECTORY "${DPC_BUILD}/lib")
target_include_directories(dpck PUBLIC
    "$<BUILD_INTERFACE:${DPC_ROOT}/include>"
    "$<BUILD_INTERFACE:${DPC_BUILD}/generated>"
    "$<INSTALL_INTERFACE:include>")
if(NOT MSVC)
    target_link_libraries(dpck PUBLIC m)
endif()
dpc_quality(dpck)
dpc_instrument(dpck)

if(DPC_CFG_PLATFORM_HOST AND DPC_CFG_HOST_BUILD_TESTS)
    enable_testing()
    enable_language(CXX)
    include(cmake/host_tests.cmake)
endif()
if(DPC_CFG_PLATFORM_ZYNQ7000)
    include(cmake/zynq.cmake)
endif()

if(DPC_CFG_HOST_BUILD_BENCHMARK)
    add_executable(dpck_bench benchmark/cases/L2/ctrl/controller/bench_dpc_pi.c)
    target_link_libraries(dpck_bench PRIVATE dpck::dpck)
    dpc_quality(dpck_bench)
    dpc_instrument(dpck_bench)
    dpc_test_assert(dpck_bench)
    if(DPC_CFG_MOD_TRIG AND DPC_CFG_MOD_QMATH AND DPC_CFG_MOD_PI_Q31 AND DPC_CFG_MOD_SVPWM_Q15 AND
       DPC_CFG_MOD_PID AND DPC_CFG_MOD_PR AND DPC_CFG_MOD_2P2Z AND DPC_CFG_MOD_3P3Z AND
       DPC_CFG_MOD_NOTCH AND DPC_CFG_MOD_SMO AND DPC_CFG_MOD_SOGI_PLL AND DPC_CFG_MOD_SRF_PLL AND
       DPC_CFG_APP_BUCK AND DPC_CFG_APP_MC_FOC AND DPC_CFG_APP_GRID_TIE AND
       DPC_CFG_APP_VIENNA_PFC AND DPC_CFG_APP_MC_BLDC)
        add_executable(dpck_bench_all benchmark/bench_all_modules.c)
        target_link_libraries(dpck_bench_all PRIVATE dpck::dpck)
        dpc_quality(dpck_bench_all)
        dpc_test_assert(dpck_bench_all)
    endif()
endif()

if(DPC_CFG_HOST_BUILD_SIL)
    add_executable(dpck_pi_sil sim/runner/dpc_pi_sil.c)
    target_link_libraries(dpck_pi_sil PRIVATE dpck::dpck)
    dpc_quality(dpck_pi_sil)
    dpc_instrument(dpck_pi_sil)
    dpc_test_assert(dpck_pi_sil)
    enable_testing()
    add_test(NAME pi_sil COMMAND dpck_pi_sil --check)
    if(DPC_CFG_APP_BUCK AND DPC_CFG_APP_MC_FOC)
        add_executable(dpck_m1_sil sim/runner/dpc_m1_sil_main.c test/sil/dpc_m1_sil.c)
        target_include_directories(dpck_m1_sil PRIVATE test/sil test/support)
        target_link_libraries(dpck_m1_sil PRIVATE dpck::dpck)
        dpc_quality(dpck_m1_sil)
        dpc_instrument(dpck_m1_sil)
        dpc_test_assert(dpck_m1_sil)
        dpc_test_fp_traps(dpck_m1_sil)
        add_test(NAME m1_closed_loop COMMAND dpck_m1_sil)
    endif()
endif()

install(TARGETS dpck EXPORT dpckTargets ARCHIVE DESTINATION lib)
if(DPC_CFG_ENABLE_F64)
    install(DIRECTORY include/ DESTINATION include FILES_MATCHING PATTERN "*.h")
else()
    install(DIRECTORY include/ DESTINATION include FILES_MATCHING PATTERN "*.h"
            PATTERN "*_f64.h" EXCLUDE)
endif()
install(FILES "${DPC_BUILD}/generated/L0/core/dpc_autoconf.h" DESTINATION include/L0/core)
include(CMakePackageConfigHelpers)
write_basic_package_version_file(
    "${DPC_BUILD}/dpckConfigVersion.cmake"
    VERSION "${PROJECT_VERSION}"
    COMPATIBILITY SameMajorVersion
)
install(EXPORT dpckTargets NAMESPACE dpck:: FILE dpckConfig.cmake DESTINATION lib/cmake/dpck)
install(FILES "${DPC_BUILD}/dpckConfigVersion.cmake" DESTINATION lib/cmake/dpck)
