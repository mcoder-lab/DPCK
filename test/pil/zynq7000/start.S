/* SPDX-License-Identifier: Apache-2.0 */
.syntax unified
.arm
.section .text.start, "ax", %progbits
.global _start
.type _start, %function
_start:
    /* QEMU 与板级入口都使用特权 ARM 模式，先屏蔽中断。 */
    cpsid if
    ldr sp, =__stack_top

    /* CP10/CP11 与 FPEXC 均需打开，硬浮点 C 代码才能执行。 */
    mrc p15, 0, r0, c1, c0, 2
    orr r0, r0, #(0xf << 20)
    mcr p15, 0, r0, c1, c0, 2
    isb
    mov r0, #(1 << 30)
    vmsr fpexc, r0

    ldr r0, =__bss_start
    ldr r1, =__bss_end
    mov r2, #0
.Lclear:
    cmp r0, r1
    strlo r2, [r0], #4
    blo .Lclear
    bl main
.Lwait:
    wfi
    b .Lwait
.size _start, . - _start
.section .note.GNU-stack, "", %progbits
