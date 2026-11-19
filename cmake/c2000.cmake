# SPDX-License-Identifier: Apache-2.0
set(TI_CGT_ROOT "$ENV{TI_CGT_ROOT}" CACHE PATH "TI C2000 CGT installation")
set(C2000WARE_ROOT "$ENV{C2000WARE_ROOT}" CACHE PATH "C2000Ware root for the optional RAM PIL")
set(dpc_ti_args
    --build "${DPC_BUILD}" --config Release
    --cgt "${TI_CGT_ROOT}")
if(NOT TI_CGT_ROOT)
    message(FATAL_ERROR "Set TI_CGT_ROOT to the TI C2000 CGT installation directory")
endif()
if(C2000WARE_ROOT)
    if(NOT DPC_CFG_CLA_MOD_PI)
        message(FATAL_ERROR "The F28377S PIL requires CLA_MOD_PI")
    endif()
    list(APPEND dpc_ti_args --ware "${C2000WARE_ROOT}")
endif()
add_custom_target(dpck ALL
    COMMAND "${Python3_EXECUTABLE}" "${DPC_ROOT}/tools/build/dpc_c2000.py" ${dpc_ti_args}
    WORKING_DIRECTORY "${DPC_ROOT}"
    USES_TERMINAL VERBATIM)

install(FILES "${DPC_BUILD}/lib/dpck.lib" DESTINATION lib)
if(DPC_CLA_SOURCES)
    install(FILES "${DPC_BUILD}/lib/dpck_cla.lib" DESTINATION lib)
endif()
install(DIRECTORY include/ DESTINATION include FILES_MATCHING PATTERN "*.h"
        PATTERN "*_f64.h" EXCLUDE)
install(FILES "${DPC_BUILD}/generated/L0/core/dpc_autoconf.h" DESTINATION include/L0/core)
