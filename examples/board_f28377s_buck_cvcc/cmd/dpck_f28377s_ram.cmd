/* SPDX-License-Identifier: Apache-2.0 */
/* TMS320F28377S C28x + CLA1 + 零停机诊断邮箱 RAM 链接脚本（C28x EABI，16 位字地址，遵循 GS11 末 8 字勘误留边）。 */

MEMORY
{
    PAGE 0 :
        CLA_PROG        : origin = 0x008800, length = 0x002800  /* LS1~LS5 (20 KB 连续) CLA1 程序区 */
        CPU_PROG        : origin = 0x00C000, length = 0x007000  /* GS0~GS6 (56 KB) CPU 零等待程序区 */

    PAGE 1 :
        CPU_STACK       : origin = 0x000400, length = 0x0003F8  /* M1 RAM 硬件栈 */
        CLA_TO_CPU_MSG  : origin = 0x001480, length = 0x000080  /* Cla1ToCpuMsgRAM (128 字) */
        CPU_TO_CLA_MSG  : origin = 0x001500, length = 0x000080  /* CpuToCla1MsgRAM (128 字) */
        CLA_DATA        : origin = 0x008000, length = 0x000800  /* LS0 RAM (4 KB) CLA1 独占数据区 */
        DPC_DIAG_RAM    : origin = 0x013000, length = 0x004000  /* GS7~GS10 (32 KB) 零停机诊断邮箱与录波 */
        CPU_DATA        : origin = 0x017000, length = 0x004FF8  /* GS11~GS14 CPU 全局数据 */
}

SECTIONS
{
    .text               : > CPU_PROG,       PAGE = 0
    .TI.ramfunc         : > CPU_PROG,       PAGE = 0,
                          LOAD_START(RamfuncsLoadStart),
                          LOAD_SIZE(RamfuncsLoadSize),
                          RUN_START(RamfuncsRunStart)
    .cinit              : > CPU_PROG,       PAGE = 0
    .init_array         : > CPU_PROG,       PAGE = 0
    .switch             : > CPU_PROG,       PAGE = 0

    .const              : > CPU_DATA,       PAGE = 1
    .data               : > CPU_DATA,       PAGE = 1
    .bss                : > CPU_DATA,       PAGE = 1
    .bss:output         : > CPU_DATA,       PAGE = 1
    .sysmem             : > CPU_DATA,       PAGE = 1
    .stack              : > CPU_STACK,      PAGE = 1

    .dpc_diag_mailbox   : > DPC_DIAG_RAM,   PAGE = 1

    Cla1Prog            : > CLA_PROG,       PAGE = 0,
                          LOAD_START(Cla1ProgLoadStart),
                          LOAD_SIZE(Cla1ProgLoadSize),
                          RUN_START(Cla1ProgRunStart)
    Cla1Data            : > CLA_DATA,       PAGE = 1, type = NOINIT
    .scratchpad         : > CLA_DATA,       PAGE = 1
    .bss_cla            : > CLA_DATA,       PAGE = 1
    .const_cla          : > CLA_DATA,       PAGE = 1,
                          LOAD_START(Cla1ConstLoadStart),
                          LOAD_SIZE(Cla1ConstLoadSize),
                          RUN_START(Cla1ConstRunStart)

    Cla1ToCpuMsgRAM     : > CLA_TO_CPU_MSG, PAGE = 1, type = NOINIT
    CpuToCla1MsgRAM     : > CPU_TO_CLA_MSG, PAGE = 1, type = NOINIT
}
