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

/* IMEM restart_reason word (phoenix.dts: qcom,msm-imem@146aa000 with
 * restart_reason@65c). The bootloader may read the reboot reason from here.
 * The "bootloader" magic is from memory of Qualcomm's downstream kernel. VERIFY */
#define PLAT_IMEM_BASE              0x146aa000UL
#define PLAT_IMEM_RESTART_REASON    (PLAT_IMEM_BASE + 0x65cUL)
#define RESTART_REASON_BOOTLOADER   0x77665500U

/* USB3 / DWC3 controller & PHYs (phoenix.dts: ssusb@a600000, dwc3@a600000,
 * qusb@88e2000, ssphy@88e8000, gcc@100000, gdsc@10f004). VERIFY on hardware. */
#define PLAT_GCC_BASE               0x00100000UL
#define PLAT_USB3_GDSC              0x0010f004UL
#define PLAT_USB3_BASE              0x0a600000UL
#define PLAT_DWC3_BASE              0x0a600000UL
#define PLAT_DWC3_SIZE              0x0000cd00UL
#define PLAT_QUSB2_PHY_BASE         0x088e2000UL
#define PLAT_QMP_PHY_BASE           0x088e8000UL

#endif /* FG12_PHOENIX_PLATFORM_H */
