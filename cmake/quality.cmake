# SPDX-License-Identifier: Apache-2.0
function(dpc_quality target)
    set_target_properties(${target} PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
    if(MSVC)
        target_compile_options(${target} PRIVATE "$<$<COMPILE_LANGUAGE:C>:/std:c11;/W4;/WX;/utf-8;/fp:strict>")
    else()
        # 逐行列出选项，避免超长生成器表达式；保留原有顺序与配置。
        set(_dpc_c_flags
            -pedantic-errors
            -Wall
            -Wextra
            -Werror
            -Wconversion
            -Wsign-conversion
            -Wdouble-promotion
            -Wfloat-equal
            -Wshadow
            -Wundef
            -Wcast-qual
            -Wcast-align
            -Wstrict-prototypes
            -Wmissing-prototypes
            -Wpointer-arith
            -Wswitch-default
            -Wvla
            -fno-common
            -fno-math-errno
            -ffp-contract=off
            -ffunction-sections
            -fdata-sections
        )
        target_compile_options(${target} PRIVATE "$<$<COMPILE_LANGUAGE:C>:${_dpc_c_flags}>")
    endif()
endfunction()

function(dpc_test_assert target)
    if(DPC_CFG_DEBUG_ASSERT_LEVEL)
        target_sources(${target} PRIVATE "${DPC_ROOT}/test/support/dpc_test_assert.c")
    endif()
endfunction()

function(dpc_test_fp_traps target)
    if(DPC_FLOAT_TRAPS)
        target_compile_definitions(${target} PRIVATE _GNU_SOURCE DPC_TEST_FLOAT_TRAPS)
    endif()
endfunction()

function(dpc_instrument target)
    if(DPC_SANITIZE)
        target_compile_options(${target} PRIVATE -fsanitize=address,undefined
            -fno-omit-frame-pointer -fno-sanitize-recover=all)
        target_link_options(${target} PUBLIC -fsanitize=address,undefined)
    endif()
    if(DPC_COVERAGE)
        target_compile_definitions(${target} PRIVATE DPC_COVERAGE_BUILD)
        target_compile_options(${target} PRIVATE --coverage)
        target_link_options(${target} PUBLIC --coverage)
    endif()
endfunction()
