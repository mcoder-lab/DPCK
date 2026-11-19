/* SPDX-License-Identifier: Apache-2.0 */
ENTRY(_start)
MEMORY
{
    DDR (rwx) : ORIGIN = 0x00100000, LENGTH = 512K
    OCM (rwx) : ORIGIN = 0x00000000, LENGTH = 128K
}

SECTIONS
{
    .text :
    {
        KEEP(*(.text.start))
        *(.text .text.*)
        *(.rodata .rodata.*)
    } > DDR
    .ARM.extab : { *(.ARM.extab*) } > DDR
    .ARM.exidx : { *(.ARM.exidx*) } > DDR
    .data : { *(.data .data.*) } > DDR
    .bss (NOLOAD) :
    {
        . = ALIGN(8);
        __bss_start = .;
        *(.bss .bss.* COMMON)
        . = ALIGN(8);
        __bss_end = .;
        . += 8K;
        __stack_top = .;
    } > DDR
    .dpc_fast_text :
    {
        . = ALIGN(4);
        *(.dpc_fast_text .dpc_fast_text.*)
    } > OCM
    .dpc_fast_data :
    {
        . = ALIGN(4);
        *(.dpc_fast_data .dpc_fast_data.*)
    } > OCM
}
