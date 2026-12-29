# SPDX-License-Identifier: Apache-2.0
cmake_minimum_required(VERSION 3.20)
project(dpck_host_energy_suite C)

find_package(dpck CONFIG REQUIRED)

add_executable(dpck_host_energy_suite main.c)
target_link_libraries(dpck_host_energy_suite PRIVATE dpck::dpck)
set_target_properties(dpck_host_energy_suite PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)
if(NOT MSVC)
    target_link_libraries(dpck_host_energy_suite PRIVATE m)
endif()
