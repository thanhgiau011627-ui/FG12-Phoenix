#ifndef FG12_PLATFORM_H
#define FG12_PLATFORM_H

/*
 * Per-platform constants. Selected by the Makefile (PLATFORM=qemu|phoenix).
 * Values marked VERIFY were taken from phoenix.dts / hardware notes and have
 * NOT yet been confirmed on real hardware.
 */
#ifdef PLATFORM_PHOENIX

#define PLAT_NAME       "phoenix"
#define PLAT_RAM_BASE   0x80000000UL    /* DDR base on SM7150 */

/* cont_splash_region (ABL-owned framebuffer), 23 MiB in phoenix.dts */
#define PLAT_FB_BASE    0x9c000000UL    /* VERIFY against /sys/firmware/fdt */
#define PLAT_FB_WIDTH   1080U
#define PLAT_FB_HEIGHT  2400U
#define PLAT_FB_STRIDE  (PLAT_FB_WIDTH * 4U)  /* VERIFY: bytes per row */

#else /* QEMU virt */

#define PLAT_NAME       "qemu"
#define PLAT_RAM_BASE   0x40000000UL

#endif

#endif /* FG12_PLATFORM_H */
