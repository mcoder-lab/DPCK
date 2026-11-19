# SPDX-License-Identifier: Apache-2.0
set(DPC_DEFCONFIG "host_test_defconfig" CACHE STRING "DPCK seed from configs/")
set(DPC_CONFIG_FILE "" CACHE FILEPATH "Explicit external Kconfig seed")
if(DPC_CONFIG_FILE)
    get_filename_component(dpc_seed "${DPC_CONFIG_FILE}" ABSOLUTE BASE_DIR "${DPC_ROOT}")
else()
    set(dpc_seed "${DPC_ROOT}/configs/${DPC_DEFCONFIG}")
endif()

file(SHA256 "${dpc_seed}" dpc_seed_hash)
string(SHA256 dpc_seed_id "${dpc_seed}:${dpc_seed_hash}")
set(dpc_stamp "${DPC_BUILD}/.dpc-seed")
set(dpc_previous "")
if(EXISTS "${dpc_stamp}")
    file(READ "${dpc_stamp}" dpc_previous)
endif()
set(dpc_cli "${Python3_EXECUTABLE}" "${DPC_ROOT}/tools/kconfig/dpc_kconfig.py")
if(NOT dpc_previous STREQUAL dpc_seed_id OR NOT EXISTS "${DPC_BUILD}/.config")
    execute_process(COMMAND ${dpc_cli} defconfig "${dpc_seed}" -o "${DPC_BUILD}"
                    COMMAND_ERROR_IS_FATAL ANY)
    file(WRITE "${dpc_stamp}" "${dpc_seed_id}")
else()
    execute_process(COMMAND ${dpc_cli} generate -o "${DPC_BUILD}"
                    COMMAND_ERROR_IS_FATAL ANY)
endif()

file(GLOB_RECURSE dpc_kconfigs CONFIGURE_DEPENDS "${DPC_ROOT}/src/*/Kconfig"
                                                 "${DPC_ROOT}/port/*Kconfig")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${DPC_ROOT}/Kconfig" "${DPC_ROOT}/tools/Kconfig.host"
    "${DPC_ROOT}/tools/kconfig/dpc_kconfig.py" "${dpc_seed}" "${DPC_BUILD}/.config"
    ${dpc_kconfigs})

include("${DPC_BUILD}/generated/dpc_sources.cmake")
foreach(dpc_ui IN ITEMS menuconfig guiconfig)
    add_custom_target(${dpc_ui}
        COMMAND ${dpc_cli} ${dpc_ui} -o "${DPC_BUILD}"
        USES_TERMINAL VERBATIM)
endforeach()
add_custom_target(savedefconfig
    COMMAND ${dpc_cli} savedefconfig "${dpc_seed}" -o "${DPC_BUILD}"
    USES_TERMINAL VERBATIM)
# 不修改仓库里的 configs/*_defconfig，先安全导出当前最小配置。
add_custom_target(exportdefconfig
    COMMAND ${dpc_cli} savedefconfig "${DPC_BUILD}/exported_defconfig" -o "${DPC_BUILD}"
    USES_TERMINAL VERBATIM)
