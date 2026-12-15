#ifndef FG12_PHOENIX_PLATFORM_H
#define FG12_PHOENIX_PLATFORM_H

/*
 * Xiaomi phoenix (Redmi K30 4G / POCO X2, SM7150) constants. Values marked
 * VERIFY were taken from phoenix.dts / hardware notes and have NOT yet been
 * confirmed on real hardware.
 */

#define PLAT_NAME       "phoenix"
#define PLAT_RAM_BASE   0x80000000UL    /* DDR base on SM7150 */

/* cont_splash_region (ABL-owned framebuffer), 23 MiB in phoenix.dts */
#define PLAT_FB_BASE    0x9c000000UL    /* VERIFY against /sys/firmware/fdt */
#define PLAT_FB_WIDTH   1080U
#define PLAT_FB_HEIGHT  2400U
#define PLAT_FB_STRIDE  (PLAT_FB_WIDTH * 4U)  /* VERIFY: bytes per row */

#endif /* FG12_PHOENIX_PLATFORM_H */
