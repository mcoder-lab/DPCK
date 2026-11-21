/* SPDX-License-Identifier: Apache-2.0 */
/* TMS320F28377S RAM + CLA1 调试链接脚本（地址以 C28x 16 位字为单位，遵循 GS11 末 8 字勘误留边）。 */
CLA_SCRATCHPAD_SIZE = 0x100;
--undef_sym=__cla_scratchpad_end
--undef_sym=__cla_scratchpad_start

MEMORY
{
    PAGE 0:
        CLA_PROGRAM     : origin = 0x00A000, length = 0x001000
        CPU_PROGRAM     : origin = 0x00C000, length = 0x006000
    PAGE 1:
        CPU_STACK       : origin = 0x000400, length = 0x0003F8
        CLA_TO_CPU      : origin = 0x001480, length = 0x000080
        CPU_TO_CLA      : origin = 0x001500, length = 0x000080
        CLA_DATA        : origin = 0x009800, length = 0x000800
        CPU_DATA        : origin = 0x012000, length = 0x005FF8
}

SECTIONS
{
    .text              : > CPU_PROGRAM, PAGE = 0
    .TI.ramfunc        : > CPU_PROGRAM, PAGE = 0
    .cinit             : > CPU_PROGRAM, PAGE = 0
    .init_array        : > CPU_PROGRAM, PAGE = 0
    .switch            : > CPU_PROGRAM, PAGE = 0
    .const             : > CPU_DATA, PAGE = 1
    .data              : > CPU_DATA, PAGE = 1
    .bss               : > CPU_DATA, PAGE = 1
    .bss:output        : > CPU_DATA, PAGE = 1
    .sysmem            : > CPU_DATA, PAGE = 1
    .stack             : > CPU_STACK, PAGE = 1

    Cla1Prog           : > CLA_PROGRAM, PAGE = 0
    Cla1Data           : > CLA_DATA, PAGE = 1, type = NOINIT
    .scratchpad        : > CLA_DATA, PAGE = 1
    .bss_cla           : > CLA_DATA, PAGE = 1
    .const_cla         : > CLA_DATA, PAGE = 1
    Cla1ToCpuMsgRAM    : > CLA_TO_CPU, PAGE = 1, type = NOINIT
    CpuToCla1MsgRAM    : > CPU_TO_CLA, PAGE = 1, type = NOINIT
}
