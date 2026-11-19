# SPDX-License-Identifier: Apache-2.0
cmake_minimum_required(VERSION 3.20)
project(dpck VERSION 0.1.0 LANGUAGES NONE)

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
endif()

if(DPC_CFG_HOST_BUILD_SIL)
    add_executable(dpck_pi_sil sim/runner/dpc_pi_sil.c)
    target_link_libraries(dpck_pi_sil PRIVATE dpck::dpck)
    dpc_quality(dpck_pi_sil)
    dpc_instrument(dpck_pi_sil)
    dpc_test_assert(dpck_pi_sil)
    enable_testing()
    add_test(NAME pi_sil COMMAND dpck_pi_sil --check)
endif()

install(TARGETS dpck EXPORT dpckTargets ARCHIVE DESTINATION lib)
install(DIRECTORY include/ DESTINATION include FILES_MATCHING PATTERN "*.h"
        PATTERN "*_f64.h" EXCLUDE)
install(FILES "${DPC_BUILD}/generated/L0/core/dpc_autoconf.h" DESTINATION include/L0/core)
install(EXPORT dpckTargets NAMESPACE dpck:: FILE dpckConfig.cmake DESTINATION lib/cmake/dpck)
