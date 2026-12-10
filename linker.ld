ENTRY(_start)

SECTIONS
{
    /* Default AArch64 kernel load address for QEMU virt and ARM64 bootloaders */
    . = 0x40080000;

    .text : ALIGN(4096)
    {
        KEEP(*(.text.boot))
        *(.text .text.*)
    }

    .rodata : ALIGN(4096)
    {
        *(.rodata .rodata.*)
    }

    .data : ALIGN(4096)
    {
        *(.data .data.*)
    }

    .bss : ALIGN(16)
    {
        __bss_start = .;
        *(.bss .bss.*)
        *(COMMON)
        . = ALIGN(16);
        __bss_end = .;
    }

    /* Dedicated downward-growing stack region above kernel sections */
    .stack (NOLOAD) : ALIGN(16)
    {
        __stack_bottom = .;
        . += 0x10000; /* 64 KiB boot stack */
        . = ALIGN(16);
        __stack_top = .;
    }

    /DISCARD/ :
    {
        *(.comment)
        *(.note*)
        *(.eh_frame*)
    }
}
