.section ".text.boot", "ax"
.global _start

/*
 * 64-byte ARM64 Linux Image header (Documentation/arm64/booting.rst).
 * QEMU and Qualcomm ABL both parse it to place the image; it must be the
 * very first thing in the binary. __image_size is defined by linker.ld.
 */
_start:
    b       real_start              /* code0: branch over the header      */
    .word   0                       /* code1                              */
    .quad   0x80000                 /* text_offset from DRAM base         */
    .quad   __image_size            /* image_size, incl. bss and stack    */
    .quad   0xa                     /* flags: LE, 4K pages, place anywhere*/
    .quad   0                       /* res2                               */
    .quad   0                       /* res3                               */
    .quad   0                       /* res4                               */
    .ascii  "ARM\x64"               /* magic, offset 0x38                 */
    .word   0                       /* res5                               */

real_start:
    /* Save DTB address passed by bootloader/QEMU in x0 */
    mov     x19, x0

    /* Keep only core 0 (Aff0..Aff2 == 0); park the rest in a WFE loop */
    mrs     x0, mpidr_el1
    and     x0, x0, #0xffffff
    cbnz    x0, secondary_halt

    /* Drop from EL2 to EL1 if booted at EL2 */
    mrs     x0, CurrentEL
    lsr     x0, x0, #2
    and     x0, x0, #3
    cmp     x0, #2
    b.ne    el1_entry

    /* Set EL1 execution state to AArch64 */
    mrs     x0, hcr_el2
    orr     x0, x0, #(1 << 31)
    msr     hcr_el2, x0

    /* Enable EL1 access to physical timer/counter */
    mrs     x0, cnthctl_el2
    orr     x0, x0, #3
    msr     cnthctl_el2, x0
    msr     cntvoff_el2, xzr

    /* Reset SCTLR_EL1 to safe defaults (MMU/caches disabled) */
    ldr     x0, =0x30d00800
    msr     sctlr_el1, x0

    /* Prepare SPSR_EL2 (EL1h with DAIF masked) and return to el1_entry */
    mov     x0, #0x3c5
    msr     spsr_el2, x0
    adr     x0, el1_entry
    msr     elr_el2, x0
    eret

el1_entry:
    /* Set up 16-byte aligned downward-growing stack */
    adrp    x0, __stack_top
    add     x0, x0, :lo12:__stack_top
    mov     sp, x0

    /* Zero-initialize .bss section (8-byte aligned range) */
    adrp    x0, __bss_start
    add     x0, x0, :lo12:__bss_start
    adrp    x1, __bss_end
    add     x1, x1, :lo12:__bss_end
bss_zero_loop:
    cmp     x0, x1
    b.hs    bss_zero_done
    str     xzr, [x0], #8
    b       bss_zero_loop
bss_zero_done:

    /* Restore DTB address into x0 and enter C kernel */
    mov     x0, x19
    bl      kernel_main

secondary_halt:
    wfe
    b       secondary_halt
