.section ".text.vectors", "ax"
.global vectors_start
.global arch_early_init

/*
 * AArch64 exception vector table.
 * Must be aligned to 2048 bytes (2 KiB).
 * 16 vectors, each 128 bytes (32 instructions) max.
 */

.macro ventry label
    .align 7
    b \label
.endm

.macro save_regs
    sub     sp, sp, #(36 * 8)
    stp     x0, x1, [sp, #(0 * 8)]
    stp     x2, x3, [sp, #(2 * 8)]
    stp     x4, x5, [sp, #(4 * 8)]
    stp     x6, x7, [sp, #(6 * 8)]
    stp     x8, x9, [sp, #(8 * 8)]
    stp     x10, x11, [sp, #(10 * 8)]
    stp     x12, x13, [sp, #(12 * 8)]
    stp     x14, x15, [sp, #(14 * 8)]
    stp     x16, x17, [sp, #(16 * 8)]
    stp     x18, x19, [sp, #(18 * 8)]
    stp     x20, x21, [sp, #(20 * 8)]
    stp     x22, x23, [sp, #(22 * 8)]
    stp     x24, x25, [sp, #(24 * 8)]
    stp     x26, x27, [sp, #(26 * 8)]
    stp     x28, x29, [sp, #(28 * 8)]
    str     x30, [sp, #(30 * 8)]

    add     x0, sp, #(36 * 8)
    str     x0, [sp, #(31 * 8)]   /* saved SP */

    mrs     x0, elr_el1
    str     x0, [sp, #(32 * 8)]
    mrs     x0, spsr_el1
    str     x0, [sp, #(33 * 8)]
    mrs     x0, esr_el1
    str     x0, [sp, #(34 * 8)]
    mrs     x0, far_el1
    str     x0, [sp, #(35 * 8)]

    mov     x0, sp                /* arg0: struct exception_frame * */
.endm

.align 11
vectors_start:
    /* Current EL with SP0 */
    ventry el1_sp0_sync
    ventry el1_sp0_irq
    ventry el1_sp0_fiq
    ventry el1_sp0_serror

    /* Current EL with SPx */
    ventry el1_spx_sync
    ventry el1_spx_irq
    ventry el1_spx_fiq
    ventry el1_spx_serror

    /* Lower EL using AArch64 */
    ventry el0_64_sync
    ventry el0_64_irq
    ventry el0_64_fiq
    ventry el0_64_serror

    /* Lower EL using AArch32 */
    ventry el0_32_sync
    ventry el0_32_irq
    ventry el0_32_fiq
    ventry el0_32_serror

el1_sp0_sync:
    save_regs
    mov x1, #0
    bl arch_exception_handler
1:  wfe
    b 1b

el1_sp0_irq:
    save_regs
    mov x1, #1
    bl arch_exception_handler
1:  wfe
    b 1b

el1_sp0_fiq:
    save_regs
    mov x1, #2
    bl arch_exception_handler
1:  wfe
    b 1b

el1_sp0_serror:
    save_regs
    mov x1, #3
    bl arch_exception_handler
1:  wfe
    b 1b

el1_spx_sync:
    save_regs
    mov x1, #4
    bl arch_exception_handler
1:  wfe
    b 1b

el1_spx_irq:
    save_regs
    mov x1, #5
    bl arch_exception_handler
1:  wfe
    b 1b

el1_spx_fiq:
    save_regs
    mov x1, #6
    bl arch_exception_handler
1:  wfe
    b 1b

el1_spx_serror:
    save_regs
    mov x1, #7
    bl arch_exception_handler
1:  wfe
    b 1b

el0_64_sync:
    save_regs
    mov x1, #8
    bl arch_exception_handler
1:  wfe
    b 1b

el0_64_irq:
    save_regs
    mov x1, #9
    bl arch_exception_handler
1:  wfe
    b 1b

el0_64_fiq:
    save_regs
    mov x1, #10
    bl arch_exception_handler
1:  wfe
    b 1b

el0_64_serror:
    save_regs
    mov x1, #11
    bl arch_exception_handler
1:  wfe
    b 1b

el0_32_sync:
    save_regs
    mov x1, #12
    bl arch_exception_handler
1:  wfe
    b 1b

el0_32_irq:
    save_regs
    mov x1, #13
    bl arch_exception_handler
1:  wfe
    b 1b

el0_32_fiq:
    save_regs
    mov x1, #14
    bl arch_exception_handler
1:  wfe
    b 1b

el0_32_serror:
    save_regs
    mov x1, #15
    bl arch_exception_handler
1:  wfe
    b 1b

arch_early_init:
    adrp    x0, vectors_start
    add     x0, x0, :lo12:vectors_start
    msr     vbar_el1, x0
    isb
    ret
