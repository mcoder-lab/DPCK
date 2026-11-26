# SPDX-License-Identifier: Apache-2.0
cmake_minimum_required(VERSION 3.20)
project(dpck_host_common_framework C)

find_package(dpck CONFIG REQUIRED)

add_executable(dpck_host_common_framework main.c)
target_include_directories(dpck_host_common_framework PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../common")
target_link_libraries(dpck_host_common_framework PRIVATE dpck::dpck)
set_target_properties(dpck_host_common_framework PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)
if(NOT MSVC)
    target_link_libraries(dpck_host_common_framework PRIVATE m)
endif()
