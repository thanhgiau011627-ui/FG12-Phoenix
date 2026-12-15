ENTRY(_start)

SECTIONS
{
    /* Load address comes from the Makefile (--defsym=LOAD_ADDR=...):
     *   qemu    0x40080000  (DRAM 0x40000000 + text_offset 0x80000)
     *   phoenix 0x80080000  (DRAM 0x80000000 + text_offset 0x80000) */
    . = LOAD_ADDR;
    _image_start = .;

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

    _end = .;
    /* Consumed by the ARM64 Image header in boot.S */
    __image_size = ABSOLUTE(_end - _image_start);

    /DISCARD/ :
    {
        *(.comment)
        *(.note*)
        *(.eh_frame*)
    }
}
