/* SPDX-License-Identifier: Apache-2.0 */
/* TMS320F28377S 上电自启 Flash + CLA1 + 零停机诊断邮箱链接脚本（自动搬运 .TI.ramfunc 与 Cla1Prog 至零等待 RAM）。 */

MEMORY
{
    PAGE 0 :
        BEGIN           : origin = 0x080000, length = 0x000002  /* Flash 启动入口跳转字 */
        FLASH_CODE      : origin = 0x080002, length = 0x01FFFE  /* Flash A~F 固件与搬运源镜像 */
        CLA_PROG        : origin = 0x008800, length = 0x002800  /* LS1~LS5 (20 KB 连续) CLA1 运行程序区 */
        CPU_RAMFUNC     : origin = 0x00C000, length = 0x001000  /* GS0 (8 KB) CPU 零等待函数运行区 */
        RESET           : origin = 0x3FFFC0, length = 0x000002

    PAGE 1 :
        BOOT_RSVD       : origin = 0x000002, length = 0x000120
        CPU_STACK       : origin = 0x000400, length = 0x0003F8  /* M1 RAM 硬件栈 */
        CLA_TO_CPU_MSG  : origin = 0x001480, length = 0x000080  /* Cla1ToCpuMsgRAM */
        CPU_TO_CLA_MSG  : origin = 0x001500, length = 0x000080  /* CpuToCla1MsgRAM */
        CLA_DATA        : origin = 0x008000, length = 0x000800  /* LS0 RAM (4 KB) CLA1 数据区 */
        DPC_DIAG_RAM    : origin = 0x00D000, length = 0x004000  /* GS1~GS4 (32 KB) 零停机诊断邮箱与录波 */
        CPU_DATA        : origin = 0x011000, length = 0x006FF8  /* GS5~GS11 CPU 全局数据 */
        FLASH_CONST     : origin = 0x0A0000, length = 0x010000  /* Flash H~I 只读常量表 */
}

SECTIONS
{
    codestart           : > BEGIN,          PAGE = 0, ALIGN(4)
    .text               : > FLASH_CODE,     PAGE = 0, ALIGN(4)
    .cinit              : > FLASH_CODE,     PAGE = 0, ALIGN(4)
    .init_array         : > FLASH_CODE,     PAGE = 0, ALIGN(4)
    .switch             : > FLASH_CODE,     PAGE = 0, ALIGN(4)
    .reset              : > RESET,          PAGE = 0, TYPE = DSECT

    .TI.ramfunc         : LOAD = FLASH_CODE,
                          RUN  = CPU_RAMFUNC,
                          LOAD_START(RamfuncsLoadStart),
                          LOAD_SIZE(RamfuncsLoadSize),
                          RUN_START(RamfuncsRunStart),
                          PAGE = 0, ALIGN(4)

    Cla1Prog            : LOAD = FLASH_CODE,
                          RUN  = CLA_PROG,
                          LOAD_START(Cla1ProgLoadStart),
                          LOAD_SIZE(Cla1ProgLoadSize),
                          RUN_START(Cla1ProgRunStart),
                          PAGE = 0, ALIGN(4)

    .const              : > FLASH_CONST,    PAGE = 1, ALIGN(4)
    .data               : > CPU_DATA,       PAGE = 1
    .bss                : > CPU_DATA,       PAGE = 1
    .bss:output         : > CPU_DATA,       PAGE = 1
    .sysmem             : > CPU_DATA,       PAGE = 1
    .stack              : > CPU_STACK,      PAGE = 1

    .dpc_diag_mailbox   : > DPC_DIAG_RAM,   PAGE = 1

    Cla1Data            : > CLA_DATA,       PAGE = 1, type = NOINIT
    .scratchpad         : > CLA_DATA,       PAGE = 1
    .bss_cla            : > CLA_DATA,       PAGE = 1
    .const_cla          : LOAD = FLASH_CONST,
                          RUN  = CLA_DATA,
                          LOAD_START(Cla1ConstLoadStart),
                          LOAD_SIZE(Cla1ConstLoadSize),
                          RUN_START(Cla1ConstRunStart),
                          PAGE = 1, ALIGN(4)

    Cla1ToCpuMsgRAM     : > CLA_TO_CPU_MSG, PAGE = 1, type = NOINIT
    CpuToCla1MsgRAM     : > CPU_TO_CLA_MSG, PAGE = 1, type = NOINIT
}
